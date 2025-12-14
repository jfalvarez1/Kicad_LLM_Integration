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

#include "ai_provider_claude.h"
#include <curl/curl.h>
#include <nlohmann/json.hpp>
#include <cstdlib>

using json = nlohmann::json;

static size_t WriteCallbackClaude( void* contents, size_t size, size_t nmemb, std::string* userp )
{
    userp->append( static_cast<char*>( contents ), size * nmemb );
    return size * nmemb;
}


CLAUDE_PROVIDER::CLAUDE_PROVIDER()
{
    m_config.apiEndpoint = wxT( "https://api.anthropic.com/v1/messages" );
    m_config.model = wxT( "claude-sonnet-4-20250514" );
    m_config.maxTokens = 4096;
    m_config.temperature = 0.7f;
    m_config.timeoutSeconds = 120;
}


wxString CLAUDE_PROVIDER::GetName() const
{
    return wxT( "Anthropic Claude" );
}


wxString CLAUDE_PROVIDER::GetId() const
{
    return wxT( "claude" );
}


bool CLAUDE_PROVIDER::SupportsVision() const
{
    // All Claude 3 and later models support vision
    return true;
}


std::vector<wxString> CLAUDE_PROVIDER::GetAvailableModels() const
{
    return {
        wxT( "claude-sonnet-4-20250514" ),
        wxT( "claude-opus-4-20250514" ),
        wxT( "claude-3-5-sonnet-20241022" ),
        wxT( "claude-3-5-haiku-20241022" ),
        wxT( "claude-3-opus-20240229" ),
        wxT( "claude-3-sonnet-20240229" ),
        wxT( "claude-3-haiku-20240307" )
    };
}


wxString CLAUDE_PROVIDER::GetDefaultModel() const
{
    return wxT( "claude-sonnet-4-20250514" );
}


bool CLAUDE_PROVIDER::IsConfigured() const
{
    return !m_config.apiKey.IsEmpty();
}


AI_RESPONSE CLAUDE_PROVIDER::Query( const wxString& aPrompt )
{
    return QueryWithImage( aPrompt, wxEmptyString, wxEmptyString );
}


AI_RESPONSE CLAUDE_PROVIDER::QueryWithImage( const wxString& aPrompt,
                                              const wxString& aImageBase64,
                                              const wxString& aMimeType )
{
    AI_RESPONSE response;

    if( !IsConfigured() )
    {
        response.error = wxT( "Anthropic API key not configured." );
        return response;
    }

    CURL* curl = curl_easy_init();
    if( !curl )
    {
        response.error = wxT( "Failed to initialize HTTP client." );
        return response;
    }

    wxString model = m_config.model.IsEmpty() ? GetDefaultModel() : m_config.model;

    // Build request body following Anthropic's Messages API format
    json requestBody;
    requestBody["model"] = model.ToStdString();
    requestBody["max_tokens"] = m_config.maxTokens;

    // Build messages array
    json messages = json::array();
    json userMessage;
    userMessage["role"] = "user";

    if( !aImageBase64.IsEmpty() )
    {
        // Multi-modal message with image
        json content = json::array();

        // Add image first (Anthropic recommends image before text)
        wxString mimeType = aMimeType.IsEmpty() ? wxT( "image/png" ) : aMimeType;
        json imageContent;
        imageContent["type"] = "image";
        imageContent["source"]["type"] = "base64";
        imageContent["source"]["media_type"] = mimeType.ToStdString();
        imageContent["source"]["data"] = aImageBase64.ToStdString();
        content.push_back( imageContent );

        // Add text
        content.push_back( { { "type", "text" }, { "text", aPrompt.ToStdString() } } );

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

    // Setup CURL with Anthropic-specific headers
    struct curl_slist* headers = nullptr;
    headers = curl_slist_append( headers, "Content-Type: application/json" );
    std::string authHeader = "x-api-key: " + m_config.apiKey.ToStdString();
    headers = curl_slist_append( headers, authHeader.c_str() );
    headers = curl_slist_append( headers, "anthropic-version: 2023-06-01" );

    curl_easy_setopt( curl, CURLOPT_URL, m_config.apiEndpoint.ToStdString().c_str() );
    curl_easy_setopt( curl, CURLOPT_HTTPHEADER, headers );
    curl_easy_setopt( curl, CURLOPT_POSTFIELDS, jsonStr.c_str() );
    curl_easy_setopt( curl, CURLOPT_WRITEFUNCTION, WriteCallbackClaude );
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
            std::string errorType = responseJson["error"]["type"].get<std::string>();
            std::string errorMsg = responseJson["error"]["message"].get<std::string>();
            response.error = wxString::Format( wxT( "Claude API Error (%s): %s" ), errorType, errorMsg );
            return response;
        }

        if( responseJson.contains( "content" ) && !responseJson["content"].empty() )
        {
            // Extract text from content blocks
            wxString fullText;
            for( const auto& block : responseJson["content"] )
            {
                if( block["type"] == "text" )
                {
                    std::string text = block["text"].get<std::string>();
                    fullText += wxString::FromUTF8( text.c_str() );
                }
            }
            response.text = fullText;
            response.success = true;

            // Extract token usage
            if( responseJson.contains( "usage" ) )
            {
                if( responseJson["usage"].contains( "input_tokens" ) )
                    response.inputTokens = responseJson["usage"]["input_tokens"].get<int>();
                if( responseJson["usage"].contains( "output_tokens" ) )
                    response.outputTokens = responseJson["usage"]["output_tokens"].get<int>();
            }
        }
        else
        {
            response.error = wxT( "Unexpected response format from Claude API." );
        }
    }
    catch( const json::exception& e )
    {
        response.error = wxString::Format( wxT( "Error parsing response: %s" ), e.what() );
    }

    return response;
}
