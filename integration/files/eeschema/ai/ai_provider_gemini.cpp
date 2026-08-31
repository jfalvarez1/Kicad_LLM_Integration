/*
 * This program source code file is part of KiCad, a free EDA CAD application.
 *
 * Copyright The KiCad Developers, see AUTHORS.txt for contributors.
 *
 * This program is free software: you can redistribute it and/or modify it
 * under the terms of the GNU General Public License as published by the
 * Free Software Foundation, either version 3 of the License, or (at your
 * option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "ai_provider_gemini.h"
#include <curl/curl.h>
#include <nlohmann/json.hpp>
#include <cstdlib>
#include <chrono>
#include <mutex>
#include <thread>

using json = nlohmann::json;

static size_t WriteCallback( void* contents, size_t size, size_t nmemb, std::string* userp )
{
    userp->append( static_cast<char*>( contents ), size * nmemb );
    return size * nmemb;
}


GEMINI_PROVIDER::GEMINI_PROVIDER()
{
    // Set default configuration
    m_config.apiEndpoint = wxT( "https://generativelanguage.googleapis.com/v1beta/models/" );
    m_config.model = wxT( "gemini-2.0-flash" );
    m_config.maxTokens = 8192;
    m_config.temperature = 0.7f;
    m_config.timeoutSeconds = 120;
}


wxString GEMINI_PROVIDER::GetName() const
{
    return wxT( "Google Gemini" );
}


wxString GEMINI_PROVIDER::GetId() const
{
    return wxT( "gemini" );
}


bool GEMINI_PROVIDER::SupportsVision() const
{
    return true;
}


std::vector<wxString> GEMINI_PROVIDER::GetAvailableModels() const
{
    return {
        wxT( "gemini-2.0-flash" ),
        wxT( "gemini-2.0-flash-thinking" ),
        wxT( "gemini-1.5-pro" ),
        wxT( "gemini-1.5-flash" ),
        wxT( "gemini-1.5-flash-8b" )
    };
}


wxString GEMINI_PROVIDER::GetDefaultModel() const
{
    return wxT( "gemini-2.0-flash" );
}


bool GEMINI_PROVIDER::IsConfigured() const
{
    return !m_config.apiKey.IsEmpty();
}


AI_RESPONSE GEMINI_PROVIDER::Query( const wxString& aPrompt )
{
    return QueryWithImage( aPrompt, wxEmptyString, wxEmptyString );
}


AI_RESPONSE GEMINI_PROVIDER::QueryWithImage( const wxString& aPrompt,
                                              const wxString& aImageBase64,
                                              const wxString& aMimeType )
{
    AI_RESPONSE response;

    if( !IsConfigured() )
    {
        response.error = wxT( "Gemini API key not configured." );
        return response;
    }

    // Serialize Gemini requests across dialogs and apply basic backoff on HTTP 429 to avoid
    // bursty multi-request behavior that can quickly exhaust quotas.
    static std::mutex s_requestMutex;
    std::unique_lock<std::mutex> lock( s_requestMutex );

    // Build API URL
    wxString model = m_config.model.IsEmpty() ? GetDefaultModel() : m_config.model;
    std::string apiUrl = m_config.apiEndpoint.ToStdString() + model.ToStdString()
                         + ":generateContent?key=" + m_config.apiKey.ToStdString();

    // Build request body
    json requestBody;
    requestBody["contents"] = json::array();
    json parts = json::array();

    // Add text prompt
    parts.push_back( { { "text", aPrompt.ToStdString() } } );

    // Add image if provided
    if( !aImageBase64.IsEmpty() )
    {
        json imagePart;
        wxString mimeType = aMimeType.IsEmpty() ? wxT( "image/png" ) : aMimeType;
        imagePart["inline_data"]["mime_type"] = mimeType.ToStdString();
        imagePart["inline_data"]["data"] = aImageBase64.ToStdString();
        parts.push_back( imagePart );
    }

    requestBody["contents"].push_back( { { "parts", parts } } );

    // Add generation config
    json generationConfig;
    generationConfig["maxOutputTokens"] = m_config.maxTokens;
    generationConfig["temperature"] = m_config.temperature;
    requestBody["generationConfig"] = generationConfig;

    std::string jsonStr = requestBody.dump();

    using namespace std::chrono;
    milliseconds backoff( 500 );
    const int maxAttempts = 4;

    for( int attempt = 0; attempt < maxAttempts; ++attempt )
    {
        std::string responseStr;

        CURL* curl = curl_easy_init();
        if( !curl )
        {
            response.error = wxT( "Failed to initialize HTTP client." );
            return response;
        }

        // Setup CURL
        struct curl_slist* headers = nullptr;
        headers = curl_slist_append( headers, "Content-Type: application/json" );

        curl_easy_setopt( curl, CURLOPT_URL, apiUrl.c_str() );
        curl_easy_setopt( curl, CURLOPT_HTTPHEADER, headers );
        curl_easy_setopt( curl, CURLOPT_POSTFIELDS, jsonStr.c_str() );
        curl_easy_setopt( curl, CURLOPT_WRITEFUNCTION, WriteCallback );
        curl_easy_setopt( curl, CURLOPT_WRITEDATA, &responseStr );
        curl_easy_setopt( curl, CURLOPT_TIMEOUT, static_cast<long>( m_config.timeoutSeconds ) );

        // SSL setup
        const char* caBundle = std::getenv( "CURL_CA_BUNDLE" );
        if( caBundle )
            curl_easy_setopt( curl, CURLOPT_CAINFO, caBundle );
        else
            curl_easy_setopt( curl, CURLOPT_CAINFO, "C:/msys64/ucrt64/etc/ssl/certs/ca-bundle.crt" );
        curl_easy_setopt( curl, CURLOPT_SSL_VERIFYPEER, 1L );
        curl_easy_setopt( curl, CURLOPT_SSL_VERIFYHOST, 2L );

        // Perform request
        CURLcode res = curl_easy_perform( curl );
        long httpCode = 0;
        curl_easy_getinfo( curl, CURLINFO_RESPONSE_CODE, &httpCode );

        curl_slist_free_all( headers );
        curl_easy_cleanup( curl );

        if( res != CURLE_OK )
        {
            response.error = wxString::Format( wxT( "HTTP request failed: %s" ), curl_easy_strerror( res ) );
            return response;
        }

        // Retry on rate limiting / quota exhaustion.
        if( httpCode == 429 && attempt + 1 < maxAttempts )
        {
            std::this_thread::sleep_for( backoff );
            backoff *= 2;
            continue;
        }

        // Parse response
        try
        {
            json responseJson = json::parse( responseStr );

            if( responseJson.contains( "error" ) )
            {
                std::string errorMsg = responseJson["error"]["message"].get<std::string>();
                response.error = wxString::Format( wxT( "Gemini API Error: %s" ), errorMsg );
                return response;
            }

            if( responseJson.contains( "candidates" ) && !responseJson["candidates"].empty() &&
                responseJson["candidates"][0].contains( "content" ) &&
                responseJson["candidates"][0]["content"].contains( "parts" ) &&
                !responseJson["candidates"][0]["content"]["parts"].empty() )
            {
                std::string textOut = responseJson["candidates"][0]["content"]["parts"][0]["text"].get<std::string>();
                response.text = wxString::FromUTF8( textOut.c_str() );
                response.success = true;

                // Extract token usage if available
                if( responseJson.contains( "usageMetadata" ) )
                {
                    if( responseJson["usageMetadata"].contains( "promptTokenCount" ) )
                        response.inputTokens = responseJson["usageMetadata"]["promptTokenCount"].get<int>();
                    if( responseJson["usageMetadata"].contains( "candidatesTokenCount" ) )
                        response.outputTokens = responseJson["usageMetadata"]["candidatesTokenCount"].get<int>();
                }
            }
            else
            {
                response.error = wxT( "Unexpected response format from Gemini API." );
            }
        }
        catch( const json::exception& e )
        {
            response.error = wxString::Format( wxT( "Error parsing response: %s" ), e.what() );
        }

        return response;
    }

    response.error = wxT( "Gemini API Error: Resource exhausted (HTTP 429)." );
    return response;
}
