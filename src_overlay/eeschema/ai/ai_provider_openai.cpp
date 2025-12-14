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

#include "ai_provider_openai.h"
#include <curl/curl.h>
#include <nlohmann/json.hpp>
#include <cstdlib>

using json = nlohmann::json;

static size_t WriteCallbackOpenAI( void* contents, size_t size, size_t nmemb, std::string* userp )
{
    userp->append( static_cast<char*>( contents ), size * nmemb );
    return size * nmemb;
}


OPENAI_PROVIDER::OPENAI_PROVIDER()
{
    m_config.apiEndpoint = wxT( "https://api.openai.com/v1/chat/completions" );
    m_config.model = wxT( "gpt-4o" );
    m_config.maxTokens = 4096;
    m_config.temperature = 0.7f;
    m_config.timeoutSeconds = 120;
}


wxString OPENAI_PROVIDER::GetName() const
{
    return wxT( "OpenAI GPT" );
}


wxString OPENAI_PROVIDER::GetId() const
{
    return wxT( "openai" );
}


bool OPENAI_PROVIDER::SupportsVision() const
{
    // GPT-4o and GPT-4 Vision support image analysis
    return m_config.model.Contains( wxT( "gpt-4o" ) ) ||
           m_config.model.Contains( wxT( "gpt-4-vision" ) ) ||
           m_config.model.Contains( wxT( "gpt-4-turbo" ) );
}


std::vector<wxString> OPENAI_PROVIDER::GetAvailableModels() const
{
    return {
        wxT( "gpt-4o" ),
        wxT( "gpt-4o-mini" ),
        wxT( "gpt-4-turbo" ),
        wxT( "gpt-4" ),
        wxT( "gpt-3.5-turbo" ),
        wxT( "o1-preview" ),
        wxT( "o1-mini" )
    };
}


wxString OPENAI_PROVIDER::GetDefaultModel() const
{
    return wxT( "gpt-4o" );
}


bool OPENAI_PROVIDER::IsConfigured() const
{
    return !m_config.apiKey.IsEmpty();
}


AI_RESPONSE OPENAI_PROVIDER::Query( const wxString& aPrompt )
{
    return QueryWithImage( aPrompt, wxEmptyString, wxEmptyString );
}


AI_RESPONSE OPENAI_PROVIDER::QueryWithImage( const wxString& aPrompt,
                                              const wxString& aImageBase64,
                                              const wxString& aMimeType )
{
    AI_RESPONSE response;

    if( !IsConfigured() )
    {
        response.error = wxT( "OpenAI API key not configured." );
        return response;
    }

    CURL* curl = curl_easy_init();
    if( !curl )
    {
        response.error = wxT( "Failed to initialize HTTP client." );
        return response;
    }

    wxString model = m_config.model.IsEmpty() ? GetDefaultModel() : m_config.model;

    // Build request body
    json requestBody;
    requestBody["model"] = model.ToStdString();
    requestBody["max_tokens"] = m_config.maxTokens;
    requestBody["temperature"] = m_config.temperature;

    // Build messages array
    json messages = json::array();
    json userMessage;
    userMessage["role"] = "user";

    if( !aImageBase64.IsEmpty() && SupportsVision() )
    {
        // Multi-modal message with image
        json content = json::array();
        content.push_back( { { "type", "text" }, { "text", aPrompt.ToStdString() } } );

        wxString mimeType = aMimeType.IsEmpty() ? wxT( "image/png" ) : aMimeType;
        std::string dataUrl = "data:" + mimeType.ToStdString() + ";base64," + aImageBase64.ToStdString();
        content.push_back( {
            { "type", "image_url" },
            { "image_url", { { "url", dataUrl } } }
        } );

        userMessage["content"] = content;
    }
    else
    {
        // Text-only message
        userMessage["content"] = aPrompt.ToStdString();
    }

    messages.push_back( userMessage );
    requestBody["messages"] = messages;

    std::string jsonStr = requestBody.dump();
    std::string responseStr;

    // Setup CURL
    struct curl_slist* headers = nullptr;
    headers = curl_slist_append( headers, "Content-Type: application/json" );
    std::string authHeader = "Authorization: Bearer " + m_config.apiKey.ToStdString();
    headers = curl_slist_append( headers, authHeader.c_str() );

    curl_easy_setopt( curl, CURLOPT_URL, m_config.apiEndpoint.ToStdString().c_str() );
    curl_easy_setopt( curl, CURLOPT_HTTPHEADER, headers );
    curl_easy_setopt( curl, CURLOPT_POSTFIELDS, jsonStr.c_str() );
    curl_easy_setopt( curl, CURLOPT_WRITEFUNCTION, WriteCallbackOpenAI );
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
    curl_slist_free_all( headers );
    curl_easy_cleanup( curl );

    if( res != CURLE_OK )
    {
        response.error = wxString::Format( wxT( "HTTP request failed: %s" ), curl_easy_strerror( res ) );
        return response;
    }

    // Parse response
    try
    {
        json responseJson = json::parse( responseStr );

        if( responseJson.contains( "error" ) )
        {
            std::string errorMsg = responseJson["error"]["message"].get<std::string>();
            response.error = wxString::Format( wxT( "OpenAI API Error: %s" ), errorMsg );
            return response;
        }

        if( responseJson.contains( "choices" ) && !responseJson["choices"].empty() &&
            responseJson["choices"][0].contains( "message" ) &&
            responseJson["choices"][0]["message"].contains( "content" ) )
        {
            std::string text = responseJson["choices"][0]["message"]["content"].get<std::string>();
            response.text = wxString::FromUTF8( text.c_str() );
            response.success = true;

            // Extract token usage
            if( responseJson.contains( "usage" ) )
            {
                if( responseJson["usage"].contains( "prompt_tokens" ) )
                    response.inputTokens = responseJson["usage"]["prompt_tokens"].get<int>();
                if( responseJson["usage"].contains( "completion_tokens" ) )
                    response.outputTokens = responseJson["usage"]["completion_tokens"].get<int>();
            }
        }
        else
        {
            response.error = wxT( "Unexpected response format from OpenAI API." );
        }
    }
    catch( const json::exception& e )
    {
        response.error = wxString::Format( wxT( "Error parsing response: %s" ), e.what() );
    }

    return response;
}
