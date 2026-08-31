#!/usr/bin/env python3
content = '''

// ============================================================================
// DIALOG_ASK_GEMINI Implementation
// ============================================================================

DIALOG_ASK_GEMINI::DIALOG_ASK_GEMINI( SCH_EDIT_FRAME* aParent ) :
        DIALOG_SHIM( aParent, wxID_ANY, wxT( "GEMINI AI INTERFACE" ), wxDefaultPosition,
                     wxSize( 750, 650 ), wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER ),
        m_parent( aParent ),
        m_animPhase( 0.0f ),
        m_scanlinePos( 0 )
{
    SetSizeHints( wxSize( 600, 500 ), wxDefaultSize );
    m_mainPanel = new SYNTHWAVE_PANEL( this );

    wxBoxSizer* dialogSizer = new wxBoxSizer( wxVERTICAL );
    dialogSizer->Add( m_mainPanel, 1, wxEXPAND );
    SetSizer( dialogSizer );

    wxBoxSizer* mainSizer = new wxBoxSizer( wxVERTICAL );

    m_titleLabel = new wxStaticText( m_mainPanel, wxID_ANY, wxT( "GEMINI AI ASSISTANT" ) );
    wxFont titleFont = m_titleLabel->GetFont();
    titleFont.SetPointSize( 18 );
    titleFont.SetWeight( wxFONTWEIGHT_BOLD );
    m_titleLabel->SetFont( titleFont );
    m_titleLabel->SetForegroundColour( SYNTH_CYAN );
    mainSizer->Add( m_titleLabel, 0, wxALL | wxALIGN_CENTER_HORIZONTAL, 15 );

    m_descLabel = new wxStaticText( m_mainPanel, wxID_ANY, wxT( "[ SCHEMATIC VISION ENABLED ]" ) );
    m_descLabel->SetForegroundColour( SYNTH_PINK );
    mainSizer->Add( m_descLabel, 0, wxBOTTOM | wxALIGN_CENTER_HORIZONTAL, 15 );

    wxBoxSizer* quickSizer = new wxBoxSizer( wxHORIZONTAL );
    m_btnAnalyze = new NEON_BUTTON( m_mainPanel, wxID_ANY, wxT( "ANALYZE" ), SYNTH_PINK );
    m_btnSuggest = new NEON_BUTTON( m_mainPanel, wxID_ANY, wxT( "SUGGEST" ), SYNTH_CYAN );
    m_btnExplain = new NEON_BUTTON( m_mainPanel, wxID_ANY, wxT( "EXPLAIN" ), SYNTH_PURPLE );
    quickSizer->Add( m_btnAnalyze, 1, wxALL | wxEXPAND, 5 );
    quickSizer->Add( m_btnSuggest, 1, wxALL | wxEXPAND, 5 );
    quickSizer->Add( m_btnExplain, 1, wxALL | wxEXPAND, 5 );
    mainSizer->Add( quickSizer, 0, wxEXPAND | wxLEFT | wxRIGHT, 15 );

    m_questionLabel = new wxStaticText( m_mainPanel, wxID_ANY, wxT( "> INPUT QUERY:" ) );
    m_questionLabel->SetForegroundColour( SYNTH_YELLOW );
    mainSizer->Add( m_questionLabel, 0, wxTOP | wxLEFT | wxRIGHT, 15 );

    m_questionInput = new wxTextCtrl( m_mainPanel, wxID_ANY, wxEmptyString, wxDefaultPosition,
                                      wxSize( -1, 70 ), wxTE_MULTILINE | wxBORDER_SIMPLE );
    m_questionInput->SetBackgroundColour( wxColour( 15, 5, 30 ) );
    m_questionInput->SetForegroundColour( SYNTH_CYAN );
    m_questionInput->SetHint( wxT( "Enter your query about the schematic..." ) );
    mainSizer->Add( m_questionInput, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 15 );

    m_askButton = new NEON_BUTTON( m_mainPanel, wxID_ANY, wxT( ">> TRANSMIT <<" ), SYNTH_PINK );
    m_askButton->SetMinSize( wxSize( 200, 45 ) );
    mainSizer->Add( m_askButton, 0, wxALIGN_CENTER_HORIZONTAL | wxBOTTOM, 15 );

    m_responseLabel = new wxStaticText( m_mainPanel, wxID_ANY, wxT( "> AI RESPONSE:" ) );
    m_responseLabel->SetForegroundColour( SYNTH_YELLOW );
    mainSizer->Add( m_responseLabel, 0, wxLEFT | wxRIGHT, 15 );

    m_responseOutput = new wxTextCtrl( m_mainPanel, wxID_ANY, wxEmptyString, wxDefaultPosition,
                                       wxDefaultSize, wxTE_MULTILINE | wxTE_READONLY | wxBORDER_SIMPLE );
    m_responseOutput->SetBackgroundColour( wxColour( 10, 3, 20 ) );
    m_responseOutput->SetForegroundColour( wxColour( 0, 255, 180 ) );
    wxFont monoFont( 10, wxFONTFAMILY_TELETYPE, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_NORMAL );
    m_responseOutput->SetFont( monoFont );
    mainSizer->Add( m_responseOutput, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 15 );

    m_closeButton = new NEON_BUTTON( m_mainPanel, wxID_CLOSE, wxT( "DISCONNECT" ), SYNTH_PURPLE );
    mainSizer->Add( m_closeButton, 0, wxALIGN_CENTER_HORIZONTAL | wxBOTTOM, 15 );

    m_mainPanel->SetSizer( mainSizer );
    Layout();
    Centre( wxBOTH );

    m_animTimer = new wxTimer( this );
    Bind( wxEVT_TIMER, &DIALOG_ASK_GEMINI::OnAnimationTimer, this );
    m_animTimer->Start( 50 );

    Bind( wxEVT_BUTTON, &DIALOG_ASK_GEMINI::OnAskButtonClick, this, m_askButton->GetId() );
    Bind( wxEVT_BUTTON, &DIALOG_ASK_GEMINI::OnCloseButtonClick, this, m_closeButton->GetId() );
    Bind( wxEVT_BUTTON, &DIALOG_ASK_GEMINI::OnQuickQuestion, this, m_btnAnalyze->GetId() );
    Bind( wxEVT_BUTTON, &DIALOG_ASK_GEMINI::OnQuickQuestion, this, m_btnSuggest->GetId() );
    Bind( wxEVT_BUTTON, &DIALOG_ASK_GEMINI::OnQuickQuestion, this, m_btnExplain->GetId() );
}

DIALOG_ASK_GEMINI::~DIALOG_ASK_GEMINI()
{
    if( m_animTimer ) { m_animTimer->Stop(); delete m_animTimer; }
}

void DIALOG_ASK_GEMINI::OnAnimationTimer( wxTimerEvent& aEvent )
{
    m_animPhase += 0.05f;
    if( m_animPhase > 6.28318f ) m_animPhase -= 6.28318f;
    m_mainPanel->SetAnimationPhase( m_animPhase );
    float pulse = 0.5f + 0.3f * sin( m_animPhase * 2.0f );
    m_askButton->SetGlowIntensity( pulse );
    float pulse2 = 0.5f + 0.2f * sin( m_animPhase * 1.5f + 1.0f );
    m_btnAnalyze->SetGlowIntensity( pulse2 );
    m_btnSuggest->SetGlowIntensity( pulse2 );
    m_btnExplain->SetGlowIntensity( pulse2 );
}

void DIALOG_ASK_GEMINI::OnNeonButtonClick( wxMouseEvent& aEvent ) { aEvent.Skip(); }
void DIALOG_ASK_GEMINI::ApplySynthwaveTheme() { }
void DIALOG_ASK_GEMINI::UpdateAnimations() { }
'''
import os
path = os.path.join(os.path.dirname(__file__), 'kicad-source', 'eeschema', 'dialogs', 'dialog_ask_gemini.cpp')
with open(path, 'a') as f:
    f.write(content)
print('Part 4 done')
