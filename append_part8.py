#!/usr/bin/env python3
content = '''

wxString DIALOG_ASK_GEMINI::QueryGeminiWithImage( const wxString& aQuestion, const wxString& aImageBase64 )
{
    wxString schematicContext = GetSchematicContext();

    wxString fullPrompt = wxT( "You are an expert electronics engineer and circuit designer assistant integrated into KiCad schematic editor. " );
    fullPrompt += wxT( "I am showing you an image of my schematic along with detailed component information.\n\n" );
    fullPrompt += wxT( "Please analyze the schematic IMAGE I am providing along with this text context:\n\n" );
    fullPrompt += schematicContext;
    fullPrompt += wxT( "\n\nUSER QUESTION:\n" );
    fullPrompt += aQuestion;
    fullPrompt += wxT( "\n\nPlease provide a detailed, helpful response based on what you see in the schematic image and the component information provided." );

    CURL* curl = curl_easy_init();
    if( !curl ) return wxT( "Error: Failed to initialize HTTP client." );

    std::string apiUrl = "https://generativelanguage.googleapis.com/v1beta/models/gemini-2.0-flash:generateContent?key=";
    apiUrl += GEMINI_API_KEY.ToStdString();

    json requestBody;
    requestBody["contents"] = json::array();
    json parts = json::array();
    parts.push_back( { { "text", fullPrompt.ToStdString() } } );

    if( !aImageBase64.IsEmpty() )
    {
        json imagePart;
        imagePart["inline_data"]["mime_type"] = "image/png";
        imagePart["inline_data"]["data"] = aImageBase64.ToStdString();
        parts.push_back( imagePart );
    }

    requestBody["contents"].push_back( { { "parts", parts } } );

    std::string jsonStr = requestBody.dump();
    std::string responseStr;

    struct curl_slist* headers = nullptr;
    headers = curl_slist_append( headers, "Content-Type: application/json" );

    curl_easy_setopt( curl, CURLOPT_URL, apiUrl.c_str() );
    curl_easy_setopt( curl, CURLOPT_HTTPHEADER, headers );
    curl_easy_setopt( curl, CURLOPT_POSTFIELDS, jsonStr.c_str() );
    curl_easy_setopt( curl, CURLOPT_WRITEFUNCTION, WriteCallback );
    curl_easy_setopt( curl, CURLOPT_WRITEDATA, &responseStr );
    curl_easy_setopt( curl, CURLOPT_TIMEOUT, 120L );

    const char* caBundle = std::getenv( "CURL_CA_BUNDLE" );
    if( caBundle )
        curl_easy_setopt( curl, CURLOPT_CAINFO, caBundle );
    else
        curl_easy_setopt( curl, CURLOPT_CAINFO, "C:/msys64/ucrt64/etc/ssl/certs/ca-bundle.crt" );
    curl_easy_setopt( curl, CURLOPT_SSL_VERIFYPEER, 1L );
    curl_easy_setopt( curl, CURLOPT_SSL_VERIFYHOST, 2L );

    CURLcode res = curl_easy_perform( curl );
    curl_slist_free_all( headers );
    curl_easy_cleanup( curl );

    if( res != CURLE_OK )
        return wxString::Format( wxT( "Error: HTTP request failed - %s" ), curl_easy_strerror( res ) );

    try
    {
        json responseJson = json::parse( responseStr );
        if( responseJson.contains( "error" ) )
        {
            std::string errorMsg = responseJson["error"]["message"].get<std::string>();
            return wxString::Format( wxT( "Gemini API Error: %s" ), errorMsg );
        }

        if( responseJson.contains( "candidates" ) && !responseJson["candidates"].empty() &&
            responseJson["candidates"][0].contains( "content" ) &&
            responseJson["candidates"][0]["content"].contains( "parts" ) &&
            !responseJson["candidates"][0]["content"]["parts"].empty() )
        {
            std::string text = responseJson["candidates"][0]["content"]["parts"][0]["text"].get<std::string>();
            return wxString::FromUTF8( text.c_str() );
        }
        return wxT( "Error: Unexpected response format from Gemini API." );
    }
    catch( const json::exception& e )
    {
        return wxString::Format( wxT( "Error parsing response: %s\n\nRaw response:\n%s" ), e.what(), responseStr );
    }
}

wxString DIALOG_ASK_GEMINI::QueryGemini( const wxString& aQuestion )
{
    wxString imageBase64 = CaptureSchematicImage();
    return QueryGeminiWithImage( aQuestion, imageBase64 );
}
'''
import os
path = os.path.join(os.path.dirname(__file__), 'kicad-source', 'eeschema', 'dialogs', 'dialog_ask_gemini.cpp')
with open(path, 'a') as f:
    f.write(content)
print('Part 8 done - File complete!')
