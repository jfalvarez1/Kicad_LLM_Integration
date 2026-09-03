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


/**
 * Is the caller going to parse this reply as JSON rather than show it as prose?
 *
 * The BOM Optimizer, Design Review and Power Analysis dialogs close their prompt with
 * "Return your response as JSON only (no Markdown, no code fences)" and then run the
 * reply through a strict parser. Only the tail is examined, so a schematic that happens
 * to mention JSON somewhere in a field cannot switch the whole request into JSON mode.
 */
static bool PromptWantsJson( const wxString& aPrompt )
{
    const size_t window = 2000;
    wxString tail = aPrompt.length() > window
                            ? aPrompt.Right( window )
                            : aPrompt;
    tail.MakeLower();

    return tail.Contains( wxT( "json only" ) )
           || tail.Contains( wxT( "as json" ) )
           || tail.Contains( wxT( "no code fences" ) );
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
    const bool wantsJson = PromptWantsJson( aPrompt );

    json options;
    options["temperature"] = m_config.temperature;

    // Max Tokens is the user's answer-length budget, but a thinking model spends the same
    // budget reasoning first and Ollama counts both against num_predict. Measured here:
    // qwen3-vl emitted 23 KB of reasoning - 5340 tokens - before answering a prompt whose
    // correct reply was eleven characters. Without headroom the Doc Generator burned all
    // 8192 tokens thinking and returned nothing, which is a failure on a setting the user
    // had no reason to think was too small.
    //
    // This applies to every request, including the ones that ask for JSON. format=json
    // constrains the answer channel, not the reasoning channel: Ollama keeps reasoning in
    // a separate "thinking" field that no grammar restricts, and Power Analysis was seen
    // spending a whole 8192-token budget in there before reaching its first brace. A
    // constrained reply is usually short enough to make that rare, not impossible.
    const int reasoningHeadroom = 16384;
    const int predict = m_config.maxTokens + reasoningHeadroom;

    options["num_predict"] = predict;

    // Make a parsed reply repeatable by pinning the sampler, not by cooling it.
    //
    // Sampling made the BOM Optimizer unrepeatable - the same board proposed a real
    // consolidation on one run and "no changes" on the next. The obvious fix, greedy
    // decoding, is not available: measured against this model with format=json,
    // temperature 0 returns zero characters, so it trades a varying answer for no answer
    // at all. A fixed seed leaves the distribution alone and just stops it wandering, so
    // the same schematic gives the same analysis twice.
    //
    // Not applied to the prose dialogs, where a fresh phrasing on a re-ask is useful
    // rather than a defect.
    if( wantsJson )
        options["seed"] = 42;

    // num_ctx has to be set explicitly. Without it Ollama uses a small default, and a
    // schematic context - plus anything the retrieval proxy injects - silently overflows
    // it: the prompt is truncated and the model runs out of room before it answers. That
    // is what made the BOM Optimizer report FAILED while the same request succeeded
    // standalone with a larger window.
    //
    // Sized from the prompt so the whole thing fits alongside the reply, then rounded up
    // to a power of two and clamped. A reasoning model spends a large part of its budget
    // thinking before it emits anything, so the headroom matters.
    const size_t promptTokensEstimate = aPrompt.length() / 3;   // ~3 chars/token, conservative
    size_t needed = promptTokensEstimate + static_cast<size_t>( predict ) + 1024;

    size_t numCtx = 8192;
    while( numCtx < needed && numCtx < 65536 )
        numCtx *= 2;

    options["num_ctx"] = numCtx;
    requestBody["options"] = options;

    // Ask the model not to reason internally. Honoured by some thinking models and
    // ignored by others - qwen3-vl ignores both this and the in-prompt /no_think switch
    // on Ollama 0.24.0 - so it is a hint, not the fix. Sent unconditionally because
    // Ollama accepts it for models with no thinking capability and ignores it there.
    requestBody["think"] = false;

    // Constrain decoding to JSON when the caller is going to parse the reply as JSON.
    //
    // This is what actually rescued the BOM Optimizer. qwen3-vl reasons at enormous
    // length - 23 KB of it, 5340 tokens, to answer a prompt whose correct reply is
    // {"ok":true} - so the whole 8192-token budget went on reasoning and the dialog got
    // an empty string and reported FAILED. With format=json the same request finishes in
    // 9 tokens with done_reason "stop", because the grammar leaves no room to think out
    // loud first.
    //
    // Detected from the prompt rather than through a new interface: the dialogs that
    // parse JSON all end with "Return your response as JSON only (no Markdown, no code
    // fences)", and the retrieval proxy already keys off the same phrase.
    if( wantsJson )
        requestBody["format"] = "json";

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

            // Ollama splits a thinking model's output into "response" and "thinking",
            // and it puts the answer in the wrong one when constrained decoding stops
            // the model from closing its reasoning block: format=json yields
            // done_reason "stop" with an empty "response" and the JSON itself sitting in
            // "thinking". Falling back keeps that answer instead of discarding it and
            // reporting an empty reply.
            //
            // Only when the model actually finished. On done_reason "length" the
            // thinking field holds a truncated interior monologue - 23 KB of it in the
            // case that prompted this - and showing that as the answer would be worse
            // than the honest "produced no output" error below.
            if( text.empty() && responseJson.value( "done_reason", "" ) == "stop"
                && responseJson.contains( "thinking" )
                && responseJson["thinking"].is_string() )
            {
                text = responseJson["thinking"].get<std::string>();
            }

            response.text = wxString::FromUTF8( text.c_str() );

            // Extract token counts if available
            if( responseJson.contains( "prompt_eval_count" ) )
                response.inputTokens = responseJson["prompt_eval_count"].get<int>();
            if( responseJson.contains( "eval_count" ) )
                response.outputTokens = responseJson["eval_count"].get<int>();

            // An empty reply is a failure, not a success with no text. A reasoning model
            // that exhausts its budget while thinking returns exactly this - HTTP 200,
            // done_reason "length", zero characters - and reporting it as success left
            // callers to fail later with something misleading, such as a JSON parse
            // error, instead of naming the real problem.
            if( response.text.Trim().IsEmpty() )
            {
                const std::string doneReason = responseJson.value( "done_reason", "" );

                if( doneReason == "length" )
                {
                    response.error = wxString::Format(
                            wxT( "%s produced no output: it used all %d tokens reasoning "
                                 "and never began an answer.\n\n"
                                 "That budget is your Max Tokens setting (%d) plus %d "
                                 "already added for reasoning, and the request asks the "
                                 "model not to reason at all - which this model ignores. "
                                 "Either raise Max Tokens in CONFIG, or pick a model that "
                                 "does not reason before answering: qwen2.5 rather than a "
                                 "qwen3 \"thinking\" model." ),
                            model, predict, m_config.maxTokens, reasoningHeadroom );
                }
                else
                {
                    response.error = wxString::Format(
                            wxT( "%s returned an empty response." ), model );
                }

                return response;
            }

            response.success = true;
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
