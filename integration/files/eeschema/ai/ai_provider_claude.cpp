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

#include <cstdlib>
#include <string>

#include <curl/curl.h>
#include <nlohmann/json.hpp>
#include <wx/filename.h>

using json = nlohmann::json;

namespace
{

size_t WriteCallbackClaude( void* aContents, size_t aSize, size_t aNmemb, std::string* aUserp )
{
    aUserp->append( static_cast<char*>( aContents ), aSize * aNmemb );
    return aSize * aNmemb;
}


/**
 * Models that take the current request surface: adaptive thinking and output_config.effort,
 * and which reject the removed `temperature` / `budget_tokens` parameters with a 400.
 */
bool IsCurrentGeneration( const wxString& aModel )
{
    static const wxString prefixes[] = {
        wxT( "claude-opus-5" ),   wxT( "claude-sonnet-5" ),  wxT( "claude-fable-5" ),
        wxT( "claude-opus-4-8" ), wxT( "claude-opus-4-7" ),  wxT( "claude-opus-4-6" ),
        wxT( "claude-sonnet-4-6" )
    };

    for( const wxString& prefix : prefixes )
    {
        if( aModel.StartsWith( prefix ) )
            return true;
    }

    return false;
}


/**
 * Point CURL at a CA bundle only when one actually exists; a non-existent CAINFO path
 * makes every request fail, which is worse than letting CURL use its own default.
 */
void ConfigureTls( CURL* aCurl )
{
    wxString bundle;

    if( const char* fromEnv = std::getenv( "CURL_CA_BUNDLE" ) )
        bundle = wxString::FromUTF8( fromEnv );
    else if( wxFileName::FileExists( wxT( "C:/msys64/ucrt64/etc/ssl/certs/ca-bundle.crt" ) ) )
        bundle = wxT( "C:/msys64/ucrt64/etc/ssl/certs/ca-bundle.crt" );

    if( !bundle.IsEmpty() && wxFileName::FileExists( bundle ) )
        curl_easy_setopt( aCurl, CURLOPT_CAINFO, bundle.ToStdString().c_str() );

    curl_easy_setopt( aCurl, CURLOPT_SSL_VERIFYPEER, 1L );
    curl_easy_setopt( aCurl, CURLOPT_SSL_VERIFYHOST, 2L );
}

} // namespace


CLAUDE_PROVIDER::CLAUDE_PROVIDER()
{
    m_config.apiEndpoint = wxT( "https://api.anthropic.com/v1/messages" );
    m_config.model = GetDefaultModel();
    m_config.maxTokens = 16000;
    m_config.temperature = 0.7f;    // retained for the settings UI; never sent (see below)
    m_config.timeoutSeconds = 300;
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
    return true;
}


std::vector<wxString> CLAUDE_PROVIDER::GetAvailableModels() const
{
    return {
        // Ordered cheapest-effort-last: Haiku for quick questions, Opus for a review you
        // are going to act on. Fable is deliberately absent - it burns through tokens
        // fast enough to be a poor default for interactive schematic work.
        wxT( "claude-opus-5" ),
        wxT( "claude-sonnet-5" ),
        wxT( "claude-haiku-4-5" ),
        wxT( "claude-opus-4-8" )
    };
}


wxString CLAUDE_PROVIDER::GetDefaultModel() const
{
    return wxT( "claude-opus-5" );
}


wxString CLAUDE_PROVIDER::GetApiKey() const
{
    if( !m_config.apiKey.IsEmpty() )
        return m_config.apiKey;

    if( const char* fromEnv = std::getenv( "ANTHROPIC_API_KEY" ) )
        return wxString::FromUTF8( fromEnv );

    return wxEmptyString;
}


bool CLAUDE_PROVIDER::IsConfigured() const
{
    return !GetApiKey().IsEmpty();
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
    const wxString apiKey = GetApiKey();

    if( apiKey.IsEmpty() )
    {
        response.error = wxT( "Anthropic API key not configured. Set it in Tools > AI "
                              "Assistant > Config, or export ANTHROPIC_API_KEY." );
        return response;
    }

    CURL* curl = curl_easy_init();

    if( !curl )
    {
        response.error = wxT( "Failed to initialize HTTP client." );
        return response;
    }

    const wxString model = m_config.model.IsEmpty() ? GetDefaultModel() : m_config.model;

    json requestBody;
    requestBody["model"] = model.ToStdString();
    requestBody["max_tokens"] = m_config.maxTokens;

    // Adaptive thinking plus an effort ceiling. Note that `temperature` and
    // `budget_tokens` were removed on these models and now return HTTP 400, so neither is
    // ever sent - m_config.temperature is kept only for the older-model code paths.
    if( IsCurrentGeneration( model ) )
    {
        requestBody["thinking"] = { { "type", "adaptive" } };
        requestBody["output_config"] = { { "effort", "high" } };
    }

    json userMessage;
    userMessage["role"] = "user";

    if( !aImageBase64.IsEmpty() )
    {
        const wxString mimeType = aMimeType.IsEmpty() ? wxT( "image/png" ) : aMimeType;

        json imageContent;
        imageContent["type"] = "image";
        imageContent["source"]["type"] = "base64";
        imageContent["source"]["media_type"] = mimeType.ToStdString();
        imageContent["source"]["data"] = aImageBase64.ToStdString();

        // Anthropic recommends the image ahead of the text it refers to.
        json content = json::array();
        content.push_back( imageContent );
        content.push_back( { { "type", "text" }, { "text", aPrompt.ToStdString() } } );

        userMessage["content"] = content;
    }
    else
    {
        userMessage["content"] = aPrompt.ToStdString();
    }

    requestBody["messages"] = json::array( { userMessage } );

    const std::string jsonStr = requestBody.dump();
    std::string responseStr;

    struct curl_slist* headers = nullptr;
    headers = curl_slist_append( headers, "Content-Type: application/json" );
    headers = curl_slist_append( headers, "anthropic-version: 2023-06-01" );

    const std::string authHeader = "x-api-key: " + apiKey.ToStdString();
    headers = curl_slist_append( headers, authHeader.c_str() );

    curl_easy_setopt( curl, CURLOPT_URL, m_config.apiEndpoint.ToStdString().c_str() );
    curl_easy_setopt( curl, CURLOPT_HTTPHEADER, headers );
    curl_easy_setopt( curl, CURLOPT_POSTFIELDS, jsonStr.c_str() );
    curl_easy_setopt( curl, CURLOPT_POSTFIELDSIZE, static_cast<long>( jsonStr.size() ) );
    curl_easy_setopt( curl, CURLOPT_WRITEFUNCTION, WriteCallbackClaude );
    curl_easy_setopt( curl, CURLOPT_WRITEDATA, &responseStr );
    curl_easy_setopt( curl, CURLOPT_TIMEOUT, static_cast<long>( m_config.timeoutSeconds ) );
    ConfigureTls( curl );

    const CURLcode res = curl_easy_perform( curl );

    long httpStatus = 0;
    curl_easy_getinfo( curl, CURLINFO_RESPONSE_CODE, &httpStatus );

    curl_slist_free_all( headers );
    curl_easy_cleanup( curl );

    if( res != CURLE_OK )
    {
        response.error = wxString::Format( wxT( "HTTP request failed: %s" ),
                                           curl_easy_strerror( res ) );
        return response;
    }

    try
    {
        const json responseJson = json::parse( responseStr );

        if( responseJson.contains( "error" ) )
        {
            const json& err = responseJson["error"];
            const std::string type = err.value( "type", "unknown_error" );
            const std::string msg = err.value( "message", "no message" );

            if( httpStatus == 429 )
            {
                response.error = wxString::Format(
                        wxT( "Claude rate limit reached (%s): %s\nWait a moment and retry." ),
                        type, msg );
            }
            else if( httpStatus == 401 || httpStatus == 403 )
            {
                // Worth spelling out: a Pro or Max subscription is the single most common
                // thing people try here, and it cannot work. That plan covers claude.ai
                // and Claude Code; this is the API, which is metered separately.
                response.error = wxString::Format(
                        wxT( "Claude rejected the API key (HTTP %ld, %s): %s\n\n"
                             "If you are using a Claude Pro or Max subscription, that is "
                             "the cause - a subscription is not an API key. This needs a "
                             "key from console.anthropic.com with credits on it." ),
                        httpStatus, type, msg );
            }
            else
            {
                response.error = wxString::Format( wxT( "Claude API error (HTTP %ld, %s): %s" ),
                                                   httpStatus, type, msg );
            }

            return response;
        }

        // A safety decline arrives as HTTP 200 with stop_reason "refusal", so this has to be
        // checked before the content blocks are read.
        if( responseJson.value( "stop_reason", "" ) == "refusal" )
        {
            wxString detail;

            if( responseJson.contains( "stop_details" ) )
            {
                const json& sd = responseJson["stop_details"];
                detail = wxString::Format( wxT( " (%s)" ),
                                           sd.value( "category", "unspecified" ) );
            }

            response.error = wxString::Format(
                    wxT( "Claude declined to answer this request%s." ), detail );
            return response;
        }

        if( responseJson.contains( "content" ) && !responseJson["content"].empty() )
        {
            wxString fullText;

            // Skip thinking blocks and keep only the visible answer.
            for( const auto& block : responseJson["content"] )
            {
                if( block.value( "type", "" ) == "text" )
                    fullText += wxString::FromUTF8( block.value( "text", "" ).c_str() );
            }

            response.text = fullText;
            response.success = !fullText.IsEmpty();

            if( !response.success )
                response.error = wxT( "Claude returned no text content." );

            if( responseJson.contains( "usage" ) )
            {
                const json& usage = responseJson["usage"];
                response.inputTokens = usage.value( "input_tokens", 0 );
                response.outputTokens = usage.value( "output_tokens", 0 );
            }

            if( responseJson.value( "stop_reason", "" ) == "max_tokens" )
            {
                response.text += wxT( "\n\n[Response truncated at the max_tokens limit - "
                                      "raise it in the AI provider settings.]" );
            }
        }
        else
        {
            response.error = wxT( "Unexpected response format from the Claude API." );
        }
    }
    catch( const json::exception& e )
    {
        response.error = wxString::Format( wxT( "Error parsing Claude response: %s" ), e.what() );
    }

    return response;
}
