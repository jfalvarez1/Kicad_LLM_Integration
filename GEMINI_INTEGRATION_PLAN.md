# Gemini LLM Integration Plan for KiCad Eeschema

## Overview

Add a built-in "Ask Gemini" feature to the KiCad Schematic Editor that can:
- Extract schematic context (symbols, nets, connections)
- Query Google Gemini API for circuit analysis and tips
- Display AI responses in a dialog

---

## Files to Create/Modify

### New Files to Create:

| File | Purpose |
|------|---------|
| `eeschema/dialogs/dialog_ask_gemini.h` | Dialog header |
| `eeschema/dialogs/dialog_ask_gemini.cpp` | Dialog implementation |

### Files to Modify:

| File | Change |
|------|--------|
| `eeschema/tools/sch_actions.h` | Add `askGemini` action declaration |
| `eeschema/tools/sch_actions.cpp` | Implement action registration |
| `eeschema/tools/sch_editor_control.h` | Add handler declaration |
| `eeschema/tools/sch_editor_control.cpp` | Implement handler + register action |
| `eeschema/menubar.cpp` | Add "Ask Gemini" menu item |
| `eeschema/CMakeLists.txt` | Add new source files |

---

## Implementation Steps

### Step 1: Add Action Declaration (sch_actions.h)

Location: After line ~200 (near other actions)
```cpp
static TOOL_ACTION askGemini;
```

### Step 2: Implement Action (sch_actions.cpp)

```cpp
TOOL_ACTION SCH_ACTIONS::askGemini( TOOL_ACTION_ARGS()
    .Name( "eeschema.EditorControl.askGemini" )
    .Scope( AS_GLOBAL )
    .FriendlyName( _( "Ask Gemini AI..." ) )
    .Tooltip( _( "Query Gemini AI about the schematic circuit" ) )
    .Icon( BITMAPS::help ) );
```

### Step 3: Add Handler to SCH_EDITOR_CONTROL (sch_editor_control.h)

```cpp
int AskGemini( const TOOL_EVENT& aEvent );
```

### Step 4: Implement Handler (sch_editor_control.cpp)

Add to `setTransitions()`:
```cpp
Go( &SCH_EDITOR_CONTROL::AskGemini, SCH_ACTIONS::askGemini.MakeEvent() );
```

Implement handler:
```cpp
int SCH_EDITOR_CONTROL::AskGemini( const TOOL_EVENT& aEvent )
{
    DIALOG_ASK_GEMINI dlg( m_frame );
    dlg.ShowModal();
    return 0;
}
```

### Step 5: Add Menu Item (menubar.cpp)

In the Inspect menu section (around line 280):
```cpp
inspectMenu->AppendSeparator();
inspectMenu->Add( SCH_ACTIONS::askGemini );
```

### Step 6: Create Dialog Header (dialog_ask_gemini.h)

```cpp
#ifndef DIALOG_ASK_GEMINI_H
#define DIALOG_ASK_GEMINI_H

#include <wx/dialog.h>
#include <wx/textctrl.h>
#include <wx/button.h>
#include <wx/stattext.h>
#include <wx/gauge.h>

class SCH_EDIT_FRAME;

class DIALOG_ASK_GEMINI : public wxDialog
{
public:
    DIALOG_ASK_GEMINI( SCH_EDIT_FRAME* aParent );
    ~DIALOG_ASK_GEMINI();

private:
    SCH_EDIT_FRAME* m_frame;

    wxTextCtrl*     m_queryInput;
    wxTextCtrl*     m_responseOutput;
    wxTextCtrl*     m_contextPreview;
    wxTextCtrl*     m_apiKeyInput;
    wxButton*       m_askButton;
    wxButton*       m_closeButton;
    wxGauge*        m_progressBar;
    wxStaticText*   m_statusLabel;

    wxString        m_apiKey;

    void OnAskButtonClick( wxCommandEvent& event );
    void OnCloseButtonClick( wxCommandEvent& event );
    void OnThreadComplete( wxThreadEvent& event );

    wxString ExtractSchematicContext();
    void SaveApiKey( const wxString& key );
    wxString LoadApiKey();
    void SendGeminiRequest( const wxString& prompt );

    DECLARE_EVENT_TABLE()
};

#endif // DIALOG_ASK_GEMINI_H
```

### Step 7: Create Dialog Implementation (dialog_ask_gemini.cpp)

```cpp
#include "dialog_ask_gemini.h"
#include "sch_edit_frame.h"
#include "schematic.h"
#include "sch_symbol.h"
#include "sch_pin.h"
#include "sch_screen.h"
#include "ee_rtree.h"
#include <wx/sizer.h>
#include <wx/statbox.h>
#include <wx/thread.h>
#include <wx/url.h>
#include <wx/sstream.h>
#include <nlohmann/json.hpp>

// Gemini API configuration
#define GEMINI_API_ENDPOINT "https://generativelanguage.googleapis.com/v1beta/models/gemini-2.0-flash:generateContent"

BEGIN_EVENT_TABLE( DIALOG_ASK_GEMINI, wxDialog )
    EVT_BUTTON( wxID_ANY, DIALOG_ASK_GEMINI::OnAskButtonClick )
    EVT_THREAD( wxID_ANY, DIALOG_ASK_GEMINI::OnThreadComplete )
END_EVENT_TABLE()

DIALOG_ASK_GEMINI::DIALOG_ASK_GEMINI( SCH_EDIT_FRAME* aParent )
    : wxDialog( aParent, wxID_ANY, _( "Ask Gemini AI" ),
                wxDefaultPosition, wxSize( 700, 600 ),
                wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER ),
      m_frame( aParent )
{
    wxBoxSizer* mainSizer = new wxBoxSizer( wxVERTICAL );

    // API Key section
    wxStaticBoxSizer* apiSizer = new wxStaticBoxSizer( wxVERTICAL, this, _( "API Key" ) );
    m_apiKeyInput = new wxTextCtrl( this, wxID_ANY, wxEmptyString,
                                     wxDefaultPosition, wxDefaultSize, wxTE_PASSWORD );
    m_apiKeyInput->SetHint( _( "Enter your Gemini API key..." ) );
    apiSizer->Add( m_apiKeyInput, 0, wxEXPAND | wxALL, 5 );
    mainSizer->Add( apiSizer, 0, wxEXPAND | wxALL, 5 );

    // Context preview
    wxStaticBoxSizer* contextSizer = new wxStaticBoxSizer( wxVERTICAL, this,
                                                            _( "Schematic Context" ) );
    m_contextPreview = new wxTextCtrl( this, wxID_ANY, wxEmptyString,
                                        wxDefaultPosition, wxSize( -1, 100 ),
                                        wxTE_MULTILINE | wxTE_READONLY );
    contextSizer->Add( m_contextPreview, 1, wxEXPAND | wxALL, 5 );
    mainSizer->Add( contextSizer, 0, wxEXPAND | wxALL, 5 );

    // Query input
    wxStaticBoxSizer* querySizer = new wxStaticBoxSizer( wxVERTICAL, this,
                                                          _( "Your Question" ) );
    m_queryInput = new wxTextCtrl( this, wxID_ANY, wxEmptyString,
                                    wxDefaultPosition, wxSize( -1, 80 ),
                                    wxTE_MULTILINE );
    m_queryInput->SetHint( _( "Ask about your circuit..." ) );
    querySizer->Add( m_queryInput, 1, wxEXPAND | wxALL, 5 );
    mainSizer->Add( querySizer, 0, wxEXPAND | wxALL, 5 );

    // Ask button
    wxBoxSizer* buttonSizer = new wxBoxSizer( wxHORIZONTAL );
    m_askButton = new wxButton( this, wxID_ANY, _( "Ask Gemini" ) );
    m_askButton->Bind( wxEVT_BUTTON, &DIALOG_ASK_GEMINI::OnAskButtonClick, this );
    buttonSizer->Add( m_askButton, 0, wxALL, 5 );

    m_progressBar = new wxGauge( this, wxID_ANY, 100 );
    m_progressBar->Hide();
    buttonSizer->Add( m_progressBar, 1, wxALL | wxALIGN_CENTER_VERTICAL, 5 );

    mainSizer->Add( buttonSizer, 0, wxEXPAND | wxALL, 5 );

    // Response output
    wxStaticBoxSizer* responseSizer = new wxStaticBoxSizer( wxVERTICAL, this,
                                                             _( "Gemini Response" ) );
    m_responseOutput = new wxTextCtrl( this, wxID_ANY, wxEmptyString,
                                        wxDefaultPosition, wxSize( -1, 200 ),
                                        wxTE_MULTILINE | wxTE_READONLY | wxTE_RICH2 );
    responseSizer->Add( m_responseOutput, 1, wxEXPAND | wxALL, 5 );
    mainSizer->Add( responseSizer, 1, wxEXPAND | wxALL, 5 );

    // Status and close
    wxBoxSizer* bottomSizer = new wxBoxSizer( wxHORIZONTAL );
    m_statusLabel = new wxStaticText( this, wxID_ANY, _( "Ready" ) );
    bottomSizer->Add( m_statusLabel, 1, wxALL | wxALIGN_CENTER_VERTICAL, 5 );

    m_closeButton = new wxButton( this, wxID_CLOSE, _( "Close" ) );
    m_closeButton->Bind( wxEVT_BUTTON, &DIALOG_ASK_GEMINI::OnCloseButtonClick, this );
    bottomSizer->Add( m_closeButton, 0, wxALL, 5 );

    mainSizer->Add( bottomSizer, 0, wxEXPAND | wxALL, 5 );

    SetSizer( mainSizer );

    // Load saved API key and extract context
    m_apiKeyInput->SetValue( LoadApiKey() );
    m_contextPreview->SetValue( ExtractSchematicContext() );

    Centre();
}

DIALOG_ASK_GEMINI::~DIALOG_ASK_GEMINI()
{
}

wxString DIALOG_ASK_GEMINI::ExtractSchematicContext()
{
    wxString context;

    if( !m_frame || !m_frame->GetScreen() )
        return _( "No schematic loaded" );

    SCH_SCREEN* screen = m_frame->GetScreen();
    EE_RTREE& items = screen->Items();

    // Extract symbols
    context << _( "=== COMPONENTS ===\n" );
    int symbolCount = 0;

    for( SCH_ITEM* item : items.OfType( SCH_SYMBOL_T ) )
    {
        SCH_SYMBOL* symbol = static_cast<SCH_SYMBOL*>( item );
        wxString ref = symbol->GetRef( &m_frame->GetCurrentSheet() );
        wxString value = symbol->GetValue( false, &m_frame->GetCurrentSheet(), false );

        context << wxString::Format( "%s: %s\n", ref, value );
        symbolCount++;
    }

    if( symbolCount == 0 )
        context << _( "(No components found)\n" );

    // Extract unique nets
    context << _( "\n=== NETS ===\n" );
    std::set<wxString> nets;

    for( SCH_ITEM* item : items.OfType( SCH_SYMBOL_T ) )
    {
        SCH_SYMBOL* symbol = static_cast<SCH_SYMBOL*>( item );
        for( const SCH_PIN* pin : symbol->GetPins() )
        {
            SCH_CONNECTION* conn = pin->Connection( &m_frame->GetCurrentSheet() );
            if( conn && !conn->Name().IsEmpty() )
                nets.insert( conn->Name() );
        }
    }

    for( const wxString& net : nets )
        context << net << "\n";

    if( nets.empty() )
        context << _( "(No nets found)\n" );

    return context;
}

void DIALOG_ASK_GEMINI::OnAskButtonClick( wxCommandEvent& event )
{
    wxString apiKey = m_apiKeyInput->GetValue().Trim();
    wxString query = m_queryInput->GetValue().Trim();

    if( apiKey.IsEmpty() )
    {
        wxMessageBox( _( "Please enter your Gemini API key" ), _( "Error" ),
                      wxOK | wxICON_ERROR );
        return;
    }

    if( query.IsEmpty() )
    {
        wxMessageBox( _( "Please enter a question" ), _( "Error" ),
                      wxOK | wxICON_ERROR );
        return;
    }

    // Save API key for future use
    SaveApiKey( apiKey );
    m_apiKey = apiKey;

    // Build full prompt with context
    wxString context = m_contextPreview->GetValue();
    wxString fullPrompt = wxString::Format(
        "You are an expert electronics engineer assistant for KiCad. "
        "Analyze the following schematic and answer the user's question.\n\n"
        "SCHEMATIC CONTEXT:\n%s\n\n"
        "USER QUESTION:\n%s\n\n"
        "Provide helpful, practical advice about the circuit.",
        context, query );

    // Update UI
    m_askButton->Enable( false );
    m_progressBar->Show();
    m_progressBar->Pulse();
    m_statusLabel->SetLabel( _( "Querying Gemini..." ) );
    m_responseOutput->SetValue( _( "Waiting for response..." ) );

    // Send request (in a real implementation, use a worker thread)
    SendGeminiRequest( fullPrompt );
}

void DIALOG_ASK_GEMINI::SendGeminiRequest( const wxString& prompt )
{
    // Note: This is a simplified synchronous implementation
    // For production, use wxThread to avoid blocking UI

    wxString url = wxString::Format( "%s?key=%s", GEMINI_API_ENDPOINT, m_apiKey );

    // Build JSON request body
    nlohmann::json requestBody;
    requestBody["contents"][0]["parts"][0]["text"] = prompt.ToStdString();
    requestBody["generationConfig"]["temperature"] = 0.7;
    requestBody["generationConfig"]["maxOutputTokens"] = 2048;

    // Use wxURL for HTTP request
    wxURL urlObj( url );
    if( urlObj.GetError() != wxURL_NOERR )
    {
        m_responseOutput->SetValue( _( "Error: Invalid URL" ) );
        m_askButton->Enable( true );
        m_progressBar->Hide();
        m_statusLabel->SetLabel( _( "Error" ) );
        return;
    }

    // Note: Full implementation would use wxHTTP POST
    // This is a placeholder showing the pattern
    m_responseOutput->SetValue(
        _( "HTTP implementation needed.\n\n"
           "The dialog structure is ready. To complete:\n"
           "1. Implement HTTP POST using wxHTTP or libcurl\n"
           "2. Parse JSON response\n"
           "3. Display result\n\n"
           "See ask_gemini.pyw for working Python reference." ) );

    m_askButton->Enable( true );
    m_progressBar->Hide();
    m_statusLabel->SetLabel( _( "Ready" ) );
}

void DIALOG_ASK_GEMINI::OnCloseButtonClick( wxCommandEvent& event )
{
    EndModal( wxID_CLOSE );
}

void DIALOG_ASK_GEMINI::OnThreadComplete( wxThreadEvent& event )
{
    m_responseOutput->SetValue( event.GetString() );
    m_askButton->Enable( true );
    m_progressBar->Hide();
    m_statusLabel->SetLabel( _( "Response received" ) );
}

void DIALOG_ASK_GEMINI::SaveApiKey( const wxString& key )
{
    wxString configPath = wxStandardPaths::Get().GetUserConfigDir() +
                          wxFileName::GetPathSeparator() + "kicad_gemini_api.txt";
    wxFile file( configPath, wxFile::write );
    if( file.IsOpened() )
        file.Write( key );
}

wxString DIALOG_ASK_GEMINI::LoadApiKey()
{
    wxString configPath = wxStandardPaths::Get().GetUserConfigDir() +
                          wxFileName::GetPathSeparator() + "kicad_gemini_api.txt";
    wxString key;
    if( wxFileExists( configPath ) )
    {
        wxFile file( configPath, wxFile::read );
        if( file.IsOpened() )
            file.ReadAll( &key );
    }
    return key.Trim();
}
```

### Step 8: Update CMakeLists.txt

Add to eeschema/CMakeLists.txt source list:
```cmake
dialogs/dialog_ask_gemini.cpp
```

---

## Build Commands

After making changes:
```bash
# In MSYS2 UCRT64 terminal:
export PATH=/ucrt64/bin:/usr/bin:$PATH
cd /c/Users/juanf/Desktop/Claude/Kicad_Chatgpt/kicad-source/build/release
make -j2 eeschema

# Copy to custom install:
cp eeschema/eeschema.exe /c/Users/juanf/Desktop/Claude/Kicad_Chatgpt/kicad-custom/bin/
cp eeschema/_eeschema.dll /c/Users/juanf/Desktop/Claude/Kicad_Chatgpt/kicad-custom/bin/
```

---

## Testing

1. Launch custom eeschema:
   ```
   C:\Users\juanf\Desktop\Claude\Kicad_Chatgpt\kicad-custom\bin\eeschema.exe
   ```

2. Open a schematic file

3. Go to **Inspect > Ask Gemini AI...**

4. Enter API key and question

5. Verify schematic context extraction

6. Test API communication

---

## API Key

Use the Gemini API key from your Python prototype:
```
REDACTED_REVOKED_KEY
```

Or get a new one from: https://makersuite.google.com/app/apikey

---

## Next Steps After Basic Implementation

1. Add threading for non-blocking API calls
2. Add error handling for network failures
3. Add response formatting (markdown rendering)
4. Add conversation history
5. Add preset questions for common circuit analysis
6. Add ability to analyze selected components only
7. Add support for hierarchical schematics

## Status Update - Session 5 (2025-12-12)
- All planned AI dialogs (Ask, BOM, Review, Doc, Power) are implemented and functional.
- Critical stability fixes applied (rate limiting, crash fixes, UI buffering).
- Project moved to maintenance/refinement phase.
