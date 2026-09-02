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

#include "ai_provider_ollama.h"
#include <curl/curl.h>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

static size_t WriteCallbackOllama( void* contents, size_t size, size_t nmemb, std::string* userp )
{
    userp->append( static_cast<char*>( contents ), size * nmemb );
    return size * nmemb;
}


OLLAMA_PROVIDER::OLLAMA_PROVIDER()
{
    m_config.apiEndpoint = wxT( "http://localhost:11434" );
    m_config.model = GetDefaultModel();
    m_config.maxTokens = 8192;
    m_config.temperature = 0.7f;
    m_config.timeoutSeconds = 600;  // Local models are slower, and may load from disk first
}


wxString OLLAMA_PROVIDER::GetName() const
{
    return wxT( "Ollama (Local)" );
}


wxString OLLAMA_PROVIDER::GetId() const
{
    return wxT( "ollama" );
}


bool OLLAMA_PROVIDER::SupportsVision() const
{
    // Vision support is a property of the loaded model, not of Ollama itself.
    wxString model = m_config.model.Lower();

    return model.Contains( wxT( "-vl" ) ) ||
           model.Contains( wxT( "llava" ) ) ||
           model.Contains( wxT( "vision" ) ) ||
           model.Contains( wxT( "bakllava" ) ) ||
           model.Contains( wxT( "moondream" ) ) ||
           model.Contains( wxT( "gemma3" ) ) ||
           model.Contains( wxT( "minicpm-v" ) );
}


std::vector<wxString> OLLAMA_PROVIDER::GetAvailableModels() const
{
    // The installed set is authoritative - ask the daemon first.
    std::vector<wxString> models = FetchAvailableModels();

    if( !models.empty() )
        return models;

    // Fallback list shown when the daemon is not reachable. Ordered by usefulness for
    // schematic work: vision-capable models can be shown the schematic image directly.
    return {
        wxT( "qwen3-vl:8b" ),       // ~6 GB  - default, fits beside a busy desktop
        wxT( "qwen3-vl:32b" ),      // ~21 GB - best quality, needs the VRAM free
        wxT( "qwen3-vl:30b" ),      // ~20 GB - MoE, faster than the 32b dense
        wxT( "qwen3-vl:4b" ),       // ~3 GB  - tight VRAM budgets
        wxT( "qwen3-coder:30b" ),
        wxT( "gemma3:27b" ),
        wxT( "llava" )
    };
}


wxString OLLAMA_PROVIDER::GetDefaultModel() const
{
    // Vision plus step-by-step STEM reasoning at ~6 GB, which still fits alongside a
    // typical desktop's VRAM usage. Deliberately not the 32b: a normal session with
    // browsers open can hold 15-18 GB of VRAM, and Ollama responds by silently splitting
    // an oversized model across CPU and GPU rather than failing - measured here at
    // 143 tok/s fully resident versus minutes per answer once split. Users with the
    // headroom can select qwen3-vl:32b from the model list.
    return wxT( "qwen3-vl:8b" );
}


bool OLLAMA_PROVIDER::IsConfigured() const
{
    // Ollama doesn't need API key, just check if endpoint is set
    return !m_config.apiEndpoint.IsEmpty();
}


bool OLLAMA_PROVIDER::IsServerRunning() const
{
    CURL* curl = curl_easy_init();
    if( !curl )
        return false;

    std::string url = m_config.apiEndpoint.ToStdString() + "/api/tags";
    std::string responseStr;

    curl_easy_setopt( curl, CURLOPT_URL, url.c_str() );
    curl_easy_setopt( curl, CURLOPT_WRITEFUNCTION, WriteCallbackOllama );
    curl_easy_setopt( curl, CURLOPT_WRITEDATA, &responseStr );
    curl_easy_setopt( curl, CURLOPT_TIMEOUT, 5L );
    curl_easy_setopt( curl, CURLOPT_CONNECTTIMEOUT, 3L );

    CURLcode res = curl_easy_perform( curl );
    curl_easy_cleanup( curl );

    return res == CURLE_OK;
}


std::vector<wxString> OLLAMA_PROVIDER::FetchAvailableModels() const
{
    std::vector<wxString> models;

    CURL* curl = curl_easy_init();
    if( !curl )
        return models;

    std::string url = m_config.apiEndpoint.ToStdString() + "/api/tags";
    std::string responseStr;

    curl_easy_setopt( curl, CURLOPT_URL, url.c_str() );
    curl_easy_setopt( curl, CURLOPT_WRITEFUNCTION, WriteCallbackOllama );
    curl_easy_setopt( curl, CURLOPT_WRITEDATA, &responseStr );
    curl_easy_setopt( curl, CURLOPT_TIMEOUT, 10L );

    CURLcode res = curl_easy_perform( curl );
    curl_easy_cleanup( curl );

    if( res != CURLE_OK )
        return models;

    try
    {
        json responseJson = json::parse( responseStr );
        if( responseJson.contains( "models" ) )
        {
            for( const auto& model : responseJson["models"] )
            {
                if( model.contains( "name" ) )
                {
                    std::string name = model["name"].get<std::string>();
                    models.push_back( wxString::FromUTF8( name.c_str() ) );
                }
            }
        }
    }
    catch( const json::exception& )
    {
        // Ignore parse errors
    }

    return models;
}


AI_RESPONSE OLLAMA_PROVIDER::Query( const wxString& aPrompt )
{
    return QueryWithImage( aPrompt, wxEmptyString, wxEmptyString );
}


AI_RESPONSE OLLAMA_PROVIDER::QueryWithImage( const wxString& aPrompt,
                                              const wxString& aImageBase64,
                                              const wxString& aMimeType )
{
    AI_RESPONSE response;

    if( !IsConfigured() )
    {
        response.error = wxT( "Ollama endpoint not configured." );
        return response;
    }

    CURL* curl = curl_easy_init();
    if( !curl )
    {
        response.error = wxT( "Failed to initialize HTTP client." );
        return response;
    }

    wxString model = m_config.model.IsEmpty() ? GetDefaultModel() : m_config.model;
    std::string apiUrl = m_config.apiEndpoint.ToStdString() + "/api/generate";

    // Build request body
    json requestBody;
    requestBody["model"] = model.ToStdString();
    requestBody["prompt"] = aPrompt.ToStdString();
    requestBody["stream"] = false;

    // Add options
    json options;
    options["temperature"] = m_config.temperature;
    options["num_predict"] = m_config.maxTokens;
    requestBody["options"] = options;

    // Add image if provided and model supports vision
    if( !aImageBase64.IsEmpty() && SupportsVision() )
    {
        json images = json::array();
        images.push_back( aImageBase64.ToStdString() );
        requestBody["images"] = images;
    }

    std::string jsonStr = requestBody.dump();
    std::string responseStr;

    // Setup CURL
    struct curl_slist* headers = nullptr;
    headers = curl_slist_append( headers, "Content-Type: application/json" );

    curl_easy_setopt( curl, CURLOPT_URL, apiUrl.c_str() );
    curl_easy_setopt( curl, CURLOPT_HTTPHEADER, headers );
    curl_easy_setopt( curl, CURLOPT_POSTFIELDS, jsonStr.c_str() );
    curl_easy_setopt( curl, CURLOPT_WRITEFUNCTION, WriteCallbackOllama );
    curl_easy_setopt( curl, CURLOPT_WRITEDATA, &responseStr );
    curl_easy_setopt( curl, CURLOPT_TIMEOUT, static_cast<long>( m_config.timeoutSeconds ) );

    // Perform request
    CURLcode res = curl_easy_perform( curl );
    curl_slist_free_all( headers );
    curl_easy_cleanup( curl );

    if( res != CURLE_OK )
    {
        if( res == CURLE_COULDNT_CONNECT )
        {
            // Name the endpoint that actually failed. Port 11435 is the retrieval proxy
            // rather than Ollama itself, and "is Ollama running?" sends people to check
            // the wrong process when the proxy is the thing that is down.
            const wxString endpoint = m_config.apiEndpoint;

            if( endpoint.Contains( wxT( ":11435" ) ) )
            {
                response.error = wxString::Format(
                        wxT( "Cannot reach the retrieval proxy at %s.\n\n"
                             "Start it with run_rag_proxy.bat, or switch this provider "
                             "back to http://localhost:11434 in CONFIG to use Ollama "
                             "directly without your document library." ),
                        endpoint );
            }
            else
            {
                response.error = wxString::Format(
                        wxT( "Cannot connect to Ollama at %s.\n\n"
                             "Start it with:  ollama serve" ),
                        endpoint );
            }
        }
        else
        {
            response.error = wxString::Format( wxT( "HTTP request failed: %s" ), curl_easy_strerror( res ) );
        }
        return response;
    }

    // Parse response
    try
    {
        json responseJson = json::parse( responseStr );

        if( responseJson.contains( "error" ) )
        {
            std::string errorMsg = responseJson["error"].get<std::string>();
            response.error = wxString::Format( wxT( "Ollama Error: %s" ), errorMsg );
            return response;
        }

        if( responseJson.contains( "response" ) )
        {
            std::string text = responseJson["response"].get<std::string>();
            response.text = wxString::FromUTF8( text.c_str() );
            response.success = true;

            // Extract token counts if available
            if( responseJson.contains( "prompt_eval_count" ) )
                response.inputTokens = responseJson["prompt_eval_count"].get<int>();
            if( responseJson.contains( "eval_count" ) )
                response.outputTokens = responseJson["eval_count"].get<int>();
        }
        else
        {
            response.error = wxT( "Unexpected response format from Ollama." );
        }
    }
    catch( const json::exception& e )
    {
        response.error = wxString::Format( wxT( "Error parsing response: %s" ), e.what() );
    }

    return response;
}
