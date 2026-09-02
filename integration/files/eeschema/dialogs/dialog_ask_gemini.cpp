/*
 * KiCad AI Dialog - Synthwave Theme
 * Multi-provider support: Gemini, OpenAI, Claude, Ollama
 * Copyright The KiCad Developers, see AUTHORS.txt for contributors.
 * GNU GPL v2 or later
 */

#include <dialogs/dialog_ask_gemini.h>
#include <dialogs/ai_ui_components.h>
#include <dialogs/panel_ai_provider.h>
#include <dialogs/panel_ai_context.h>
#include <sch_edit_frame.h>
#include <schematic.h>
#include <sch_screen.h>
#include <sch_symbol.h>
#include <sch_sheet.h>
#include <sch_line.h>
#include <sch_label.h>
#include <sch_text.h>
#include <sch_pin.h>
#include <connection_graph.h>
#include <wx/msgdlg.h>
#include <wx/app.h>
#include <wx/url.h>
#include <wx/sstream.h>
#include <wx/protocol/http.h>
#include <wx/wfstream.h>
#include <wx/mstream.h>
#include <wx/base64.h>
#include <wx/dcmemory.h>
#include <wx/dcscreen.h>
#include <wx/image.h>
#include <wx/graphics.h>
#include <wx/textdlg.h>
#include <wx/clipbrd.h>
#include <wx/dataobj.h>
#include <curl/curl.h>
#include <nlohmann/json.hpp>
#include <cstdlib>
#include <cmath>
#include <thread>
#include <gal/graphics_abstraction_layer.h>
#include <sch_render_settings.h>
#include <gr_basic.h>
#include <base_screen.h>
#include <sch_painter.h>
#include <advanced_config.h>
#include <eeschema_settings.h>
#include <printing/sch_printout.h>
#include <ai/ai_provider.h>
#include <ai/ai_context.h>

using json = nlohmann::json;

const wxColour DIALOG_ASK_GEMINI::SYNTH_BG_DARK( 13, 2, 33 );
const wxColour DIALOG_ASK_GEMINI::SYNTH_BG_MID( 25, 10, 56 );
const wxColour DIALOG_ASK_GEMINI::SYNTH_PINK( 255, 41, 117 );
const wxColour DIALOG_ASK_GEMINI::SYNTH_CYAN( 0, 255, 255 );
const wxColour DIALOG_ASK_GEMINI::SYNTH_PURPLE( 157, 78, 221 );
const wxColour DIALOG_ASK_GEMINI::SYNTH_YELLOW( 255, 230, 109 );
const wxColour DIALOG_ASK_GEMINI::SYNTH_TEXT( 255, 255, 255 );


// ============================================================================
// SYNTH_LABEL Implementation - True transparency on Windows
// ============================================================================

SYNTH_LABEL::SYNTH_LABEL( wxWindow* aParent, wxWindowID aId, const wxString& aLabel,
                          const wxPoint& aPos, const wxSize& aSize, long aStyle ) :
        wxWindow( aParent, aId, aPos, aSize, wxTRANSPARENT_WINDOW | aStyle ),
        m_label( aLabel ),
        m_foregroundColour( *wxWHITE )
{
    m_font = aParent->GetFont();
    SetBackgroundStyle( wxBG_STYLE_PAINT );
    Bind( wxEVT_PAINT, &SYNTH_LABEL::OnPaint, this );
    Bind( wxEVT_ERASE_BACKGROUND, &SYNTH_LABEL::OnEraseBackground, this );

    // Calculate initial size based on text
    InvalidateBestSize();
    SetMinSize( DoGetBestSize() );
}

void SYNTH_LABEL::SetLabel( const wxString& aLabel )
{
    m_label = aLabel;
    InvalidateBestSize();
    SetMinSize( DoGetBestSize() );
    Refresh();
}

bool SYNTH_LABEL::SetForegroundColour( const wxColour& aColour )
{
    m_foregroundColour = aColour;
    Refresh();
    return true;
}

bool SYNTH_LABEL::SetFont( const wxFont& aFont )
{
    m_font = aFont;
    InvalidateBestSize();
    SetMinSize( DoGetBestSize() );
    Refresh();
    return true;
}

wxSize SYNTH_LABEL::DoGetBestSize() const
{
    // Use wxScreenDC instead of wxClientDC to avoid crash on uninitialized window
    wxScreenDC dc;
    dc.SetFont( m_font );
    wxSize textSize = dc.GetTextExtent( m_label );
    return wxSize( textSize.GetWidth() + 4, textSize.GetHeight() + 4 );
}

void SYNTH_LABEL::OnPaint( wxPaintEvent& aEvent )
{
    wxPaintDC dc( this );

    // Do NOT fill background - let parent show through
    dc.SetBackgroundMode( wxTRANSPARENT );
    dc.SetFont( m_font );
    dc.SetTextForeground( m_foregroundColour );
    dc.DrawText( m_label, 2, 2 );
}


// ============================================================================
// SYNTHWAVE_PANEL Implementation
// ============================================================================

SYNTHWAVE_PANEL::SYNTHWAVE_PANEL( wxWindow* aParent ) :
        wxPanel( aParent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxFULL_REPAINT_ON_RESIZE ),
        m_animPhase( 0.0f )
{
    SetBackgroundStyle( wxBG_STYLE_PAINT );
    Bind( wxEVT_PAINT, &SYNTHWAVE_PANEL::OnPaint, this );
    Bind( wxEVT_ERASE_BACKGROUND, &SYNTHWAVE_PANEL::OnEraseBackground, this );
}


void SYNTHWAVE_PANEL::OnPaint( wxPaintEvent& aEvent )
{
    wxBufferedPaintDC dc( this );
    const wxSize size = GetClientSize();
    const int width = size.GetWidth();
    const int height = size.GetHeight();

    // Outrun palette. Kept together so the whole dialog can be retuned from one place.
    const wxColour VOID_BG(  11,   1,  22 );   // content background - deliberately flat
    const wxColour SKY_TOP(  18,   4,  43 );
    const wxColour SKY_MID(  59,  17,  99 );
    const wxColour SKY_LOW( 139,  30,  91 );
    const wxColour GOLD(    255, 230, 109 );
    const wxColour AMBER(   255, 162,  58 );
    const wxColour CORAL(   255,  95, 109 );
    const wxColour MAGENTA( 255,  46, 136 );
    const wxColour CYAN(      0, 229, 255 );
    const wxColour GRID_MAG( 180,  38, 122 );

    if( width < 10 || height < 10 )
    {
        dc.SetBackground( wxBrush( VOID_BG ) );
        dc.Clear();
        return;
    }

    // Flat base first: everything outside the scene band is a calm dark surface, so text
    // contrast never depends on where a control happens to land.
    dc.SetBackground( wxBrush( VOID_BG ) );
    dc.Clear();

    const int centerX = width / 2;

    // The decorative band, and nothing is laid out inside it - the sizer reserves this
    // much at the top (see SCENE_BAND_H). Drawing scenery behind opaque controls just
    // half-hides the art and puts labels on top of grid lines; giving it its own strip
    // makes it deliberate. Capped so a taller dialog gives its space to the answer.
    int sceneH = static_cast<int>( height * 0.17f );
    sceneH = std::max( 96, std::min( sceneH, 132 ) );
    const int horizonY = static_cast<int>( sceneH * 0.72f );

    // ---------------------------------------------------------------- sky
    for( int y = 0; y < horizonY; y++ )
    {
        const float t = static_cast<float>( y ) / static_cast<float>( horizonY );
        wxColour a, b;
        float u;

        if( t < 0.55f )
        {
            a = SKY_TOP; b = SKY_MID; u = t / 0.55f;
        }
        else
        {
            a = SKY_MID; b = SKY_LOW; u = ( t - 0.55f ) / 0.45f;
        }

        dc.SetPen( wxPen( wxColour(
                static_cast<int>( a.Red()   + ( b.Red()   - a.Red()   ) * u ),
                static_cast<int>( a.Green() + ( b.Green() - a.Green() ) * u ),
                static_cast<int>( a.Blue()  + ( b.Blue()  - a.Blue()  ) * u ) ) ) );
        dc.DrawLine( 0, y, width, y );
    }

    // ---------------------------------------------------------------- sun
    // Drawn scanline by scanline: a vertical gold -> magenta gradient with horizontal
    // slits that thicken toward the bottom. That gradient and those widening slits are
    // what actually reads as "synthwave"; a radial blend does not.
    const int sunR = std::max( 28, static_cast<int>( sceneH * 0.58f ) );
    const int sunCY = horizonY - static_cast<int>( sunR * 0.05f );

    for( int dy = -sunR; dy <= sunR; dy++ )
    {
        const int y = sunCY + dy;

        if( y < 0 || y >= horizonY )
            continue;                       // clipped by the horizon, never below it

        const float d = static_cast<float>( dy + sunR ) / static_cast<float>( 2 * sunR );

        // Slits: none across the top third, then progressively taller gaps.
        if( d > 0.34f )
        {
            const int period = std::max( 4, static_cast<int>( 16 - 10 * d ) );
            const int gap = std::max( 1, static_cast<int>( 1 + 5 * ( d - 0.34f ) ) );

            if( ( ( y - sunCY ) % period + period ) % period < gap )
                continue;
        }

        wxColour a, b;
        float u;

        if( d < 0.4f )       { a = GOLD;  b = AMBER;   u = d / 0.4f; }
        else if( d < 0.72f ) { a = AMBER; b = CORAL;   u = ( d - 0.4f ) / 0.32f; }
        else                 { a = CORAL; b = MAGENTA; u = ( d - 0.72f ) / 0.28f; }

        const int halfW = static_cast<int>(
                std::sqrt( static_cast<float>( sunR * sunR - dy * dy ) ) );

        dc.SetPen( wxPen( wxColour(
                static_cast<int>( a.Red()   + ( b.Red()   - a.Red()   ) * u ),
                static_cast<int>( a.Green() + ( b.Green() - a.Green() ) * u ),
                static_cast<int>( a.Blue()  + ( b.Blue()  - a.Blue()  ) * u ) ) ) );
        dc.DrawLine( centerX - halfW, y, centerX + halfW, y );
    }

    // ------------------------------------------------------------- horizon
    dc.SetPen( wxPen( MAGENTA, 3 ) );
    dc.DrawLine( 0, horizonY - 1, width, horizonY - 1 );
    dc.SetPen( wxPen( CYAN, 1 ) );
    dc.DrawLine( 0, horizonY, width, horizonY );

    // ---------------------------------------------------------------- grid
    // Stops at the bottom of the band, so no control ever sits on a grid line.
    const int gridH = std::max( 0, sceneH - horizonY );

    if( gridH > 6 )
    {
        // Receding horizontals: exponential spacing reads as distance.
        for( int i = 1; i <= 9; i++ )
        {
            const float f = static_cast<float>( i ) / 9.0f;
            const int y = horizonY + static_cast<int>( gridH * f * f );

            if( y >= horizonY + gridH )
                break;

            const int fade = static_cast<int>( 30 + 120 * ( 1.0f - f ) );
            dc.SetPen( wxPen( wxColour( GRID_MAG.Red(), GRID_MAG.Green(),
                                        GRID_MAG.Blue(), fade ), 1 ) );
            dc.DrawLine( 0, y, width, y );
        }

        // Converging verticals, all meeting at the vanishing point.
        for( int i = -10; i <= 10; i++ )
        {
            if( i == 0 )
                continue;

            const int xBottom = centerX + i * ( width / 6 );
            const int fade = std::max( 0, 90 - std::abs( i ) * 7 );

            if( fade <= 8 )
                continue;

            dc.SetPen( wxPen( wxColour( CYAN.Red(), CYAN.Green(), CYAN.Blue(), fade ), 1 ) );
            dc.DrawLine( centerX, horizonY, xBottom, horizonY + gridH );
        }

        // Fade the grid into the flat background rather than cutting it off.
        for( int y = horizonY + gridH / 2; y < horizonY + gridH; y++ )
        {
            const float t = static_cast<float>( y - ( horizonY + gridH / 2 ) )
                            / static_cast<float>( std::max( 1, gridH / 2 ) );
            dc.SetPen( wxPen( wxColour( VOID_BG.Red(), VOID_BG.Green(), VOID_BG.Blue(),
                                        static_cast<int>( 255 * t ) ) ) );
            dc.DrawLine( 0, y, width, y );
        }
    }
}


// ============================================================================
// NEON_BUTTON Implementation
// ============================================================================

NEON_BUTTON::NEON_BUTTON( wxWindow* aParent, wxWindowID aId, const wxString& aLabel,
                          const wxColour& aGlowColor ) :
        wxPanel( aParent, aId, wxDefaultPosition, wxSize( 150, 40 ), wxFULL_REPAINT_ON_RESIZE ),
        m_label( aLabel ),
        m_glowColor( aGlowColor ),
        m_glowIntensity( 0.5f ),
        m_hovered( false ),
        m_pressed( false ),
        m_enabled( true )
{
    SetBackgroundStyle( wxBG_STYLE_PAINT );
    SetCursor( wxCursor( wxCURSOR_HAND ) );
    Bind( wxEVT_PAINT, &NEON_BUTTON::OnPaint, this );
    Bind( wxEVT_ERASE_BACKGROUND, &NEON_BUTTON::OnEraseBackground, this );
    Bind( wxEVT_ENTER_WINDOW, &NEON_BUTTON::OnMouseEnter, this );
    Bind( wxEVT_LEAVE_WINDOW, &NEON_BUTTON::OnMouseLeave, this );
    Bind( wxEVT_LEFT_DOWN, &NEON_BUTTON::OnMouseDown, this );
    Bind( wxEVT_LEFT_UP, &NEON_BUTTON::OnMouseUp, this );
}

void NEON_BUTTON::SetGlowIntensity( float aIntensity ) { m_glowIntensity = aIntensity; Refresh(); }

void NEON_BUTTON::OnPaint( wxPaintEvent& aEvent )
{
    wxBufferedPaintDC dc( this );
    wxSize size = GetClientSize();
    int width = size.GetWidth();
    int height = size.GetHeight();

    // Safety check: avoid painting on zero-sized or very small window
    if( width < 10 || height < 10 )
    {
        dc.SetBackground( wxBrush( wxColour( 20, 5, 40 ) ) );
        dc.Clear();
        return;
    }

    dc.SetBrush( wxBrush( wxColour( 20, 5, 40 ) ) );
    dc.SetPen( *wxTRANSPARENT_PEN );
    dc.DrawRectangle( 0, 0, width, height );

    float intensity = m_enabled ? m_glowIntensity : 0.2f;
    if( m_hovered && m_enabled ) intensity = std::min( 1.0f, intensity + 0.3f );
    if( m_pressed && m_enabled ) intensity = 1.0f;

    for( int i = 4; i >= 0; i-- )
    {
        int alpha = static_cast<int>( 30 * intensity * ( 5 - i ) / 5.0f );
        dc.SetPen( wxPen( wxColour( m_glowColor.Red(), m_glowColor.Green(), m_glowColor.Blue(), alpha ), 2 ) );
        dc.SetBrush( *wxTRANSPARENT_BRUSH );
        dc.DrawRoundedRectangle( i, i, size.GetWidth() - 2 * i, size.GetHeight() - 2 * i, 5 );
    }

    int borderAlpha = static_cast<int>( 150 + 105 * intensity );
    dc.SetPen( wxPen( wxColour( m_glowColor.Red(), m_glowColor.Green(), m_glowColor.Blue(), borderAlpha ), 2 ) );
    dc.SetBrush( *wxTRANSPARENT_BRUSH );
    dc.DrawRoundedRectangle( 2, 2, size.GetWidth() - 4, size.GetHeight() - 4, 5 );

    wxFont font = GetFont();
    font.SetWeight( wxFONTWEIGHT_BOLD );
    dc.SetFont( font );
    wxSize textSize = dc.GetTextExtent( m_label );
    int textX = ( size.GetWidth() - textSize.GetWidth() ) / 2;
    int textY = ( size.GetHeight() - textSize.GetHeight() ) / 2;

    if( m_enabled )
    {
        dc.SetTextForeground( wxColour( m_glowColor.Red(), m_glowColor.Green(), m_glowColor.Blue(), static_cast<int>( 80 * intensity ) ) );
        dc.DrawText( m_label, textX - 1, textY );
        dc.DrawText( m_label, textX + 1, textY );
        dc.DrawText( m_label, textX, textY - 1 );
        dc.DrawText( m_label, textX, textY + 1 );
    }
    dc.SetTextForeground( m_enabled ? wxColour( 255, 255, 255 ) : wxColour( 100, 100, 100 ) );
    dc.DrawText( m_label, textX, textY );
}

void NEON_BUTTON::OnMouseEnter( wxMouseEvent& aEvent ) { m_hovered = true; Refresh(); aEvent.Skip(); }
void NEON_BUTTON::OnMouseLeave( wxMouseEvent& aEvent ) { m_hovered = false; m_pressed = false; Refresh(); aEvent.Skip(); }
void NEON_BUTTON::OnMouseDown( wxMouseEvent& aEvent ) { if( m_enabled ) { m_pressed = true; Refresh(); } aEvent.Skip(); }
void NEON_BUTTON::OnMouseUp( wxMouseEvent& aEvent )
{
    if( m_enabled && m_pressed )
    {
        m_pressed = false;
        Refresh();
        wxCommandEvent clickEvent( wxEVT_BUTTON, GetId() );
        clickEvent.SetEventObject( this );
        ProcessWindowEvent( clickEvent );
    }
    aEvent.Skip();
}


// ============================================================================
// DIALOG_ASK_GEMINI Implementation
// ============================================================================

DIALOG_ASK_GEMINI::DIALOG_ASK_GEMINI( SCH_EDIT_FRAME* aParent ) :
        // Sized for reading. Answers are the reason this dialog exists, and at the old
        // 750x700 the fixed chrome left the response box about three lines tall.
        DIALOG_SHIM( aParent, wxID_ANY, wxT( "AI Schematic Assistant" ), wxDefaultPosition,
                     wxSize( 1000, 820 ), wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER ),
        m_parent( aParent ),
        m_animPhase( 0.0f ),
        m_scanlinePos( 0 )
{
    m_alive = std::make_shared<std::atomic<bool>>( true );
    m_requestToken = 0;
    m_queryInProgress = false;

    SetSizeHints( wxSize( 720, 620 ), wxDefaultSize );
    m_mainPanel = new SYNTHWAVE_PANEL( this );

    wxBoxSizer* dialogSizer = new wxBoxSizer( wxVERTICAL );
    dialogSizer->Add( m_mainPanel, 1, wxEXPAND );
    SetSizer( dialogSizer );

    wxBoxSizer* mainSizer = new wxBoxSizer( wxVERTICAL );

    const int MARGIN = 14;

    // Reserve the decorative band at the top so no control is laid out over the scene.
    // Must track the sceneH calculation in SYNTHWAVE_PANEL::OnPaint.
    const int SCENE_BAND_H = 118;
    mainSizer->AddSpacer( SCENE_BAND_H );

    // The window title bar already reads "AI Schematic Assistant", so the old 18pt
    // in-panel heading and the "[ MULTI-MODEL VISION ENABLED ]" banner were repeating it
    // and decorating. Between them they cost about 95px of height that the answer needed.
    // They are kept as members but no longer take space in the layout.
    m_titleLabel = nullptr;
    m_descLabel = nullptr;

    // --- settings strip: full width rather than centred, so the dropdowns are readable
    m_aiProviderPanel = new PANEL_AI_PROVIDER( m_mainPanel );
    mainSizer->Add( m_aiProviderPanel, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, MARGIN );

    m_aiContextPanel = new PANEL_AI_CONTEXT( m_mainPanel );
    mainSizer->Add( m_aiContextPanel, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, MARGIN );

    // --- feedback: what the assistant is doing right now
    m_statusIndicator = new AI_STATUS_INDICATOR( m_mainPanel );
    m_statusIndicator->SetStatus( AI_STATUS_INDICATOR::READY );
    mainSizer->Add( m_statusIndicator, 0, wxALIGN_CENTER_HORIZONTAL | wxTOP, 10 );

    m_progressBar = new AI_PROGRESS_BAR( m_mainPanel, AI_COLORS::NEON_CYAN );
    m_progressBar->SetProgress( 0 );
    mainSizer->Add( m_progressBar, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, MARGIN );

    // --- one-click starting points. Tooltips because three verbs alone do not say what
    //     they will actually ask.
    wxBoxSizer* quickSizer = new wxBoxSizer( wxHORIZONTAL );
    m_btnAnalyze = new NEON_BUTTON( m_mainPanel, wxID_ANY, wxT( "ANALYZE" ), SYNTH_PINK );
    m_btnSuggest = new NEON_BUTTON( m_mainPanel, wxID_ANY, wxT( "SUGGEST" ), SYNTH_CYAN );
    m_btnExplain = new NEON_BUTTON( m_mainPanel, wxID_ANY, wxT( "EXPLAIN" ), SYNTH_PURPLE );
    m_btnAnalyze->SetToolTip( wxT( "Review this schematic for problems and risks" ) );
    m_btnSuggest->SetToolTip( wxT( "Suggest improvements to this design" ) );
    m_btnExplain->SetToolTip( wxT( "Explain what this circuit does, block by block" ) );
    quickSizer->Add( m_btnAnalyze, 1, wxRIGHT | wxEXPAND, 6 );
    quickSizer->Add( m_btnSuggest, 1, wxRIGHT | wxEXPAND, 6 );
    quickSizer->Add( m_btnExplain, 1, wxEXPAND );
    mainSizer->Add( quickSizer, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, MARGIN );

    // --- ask
    m_questionLabel = new SYNTH_LABEL( m_mainPanel, wxID_ANY, wxT( "YOUR QUESTION" ) );
    m_questionLabel->SetForegroundColour( SYNTH_YELLOW );
    mainSizer->Add( m_questionLabel, 0, wxLEFT | wxRIGHT | wxTOP, MARGIN );

    m_questionInput = new wxTextCtrl( m_mainPanel, wxID_ANY, wxEmptyString, wxDefaultPosition,
                                      wxSize( -1, 70 ), wxTE_MULTILINE | wxBORDER_SIMPLE );
    m_questionInput->SetBackgroundColour( wxColour( 15, 5, 30 ) );
    m_questionInput->SetForegroundColour( SYNTH_CYAN );
    m_questionInput->SetHint( wxT( "Ask about this schematic - Ctrl+Enter to send" ) );
    // Grows a little with the dialog, but far less than the answer below it.
    mainSizer->Add( m_questionInput, 1, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, MARGIN );

    m_askButton = new NEON_BUTTON( m_mainPanel, wxID_ANY, wxT( "ASK" ), SYNTH_PINK );
    m_askButton->SetMinSize( wxSize( 220, 44 ) );
    m_askButton->SetToolTip( wxT( "Send the question with the schematic as context (Ctrl+Enter)" ) );
    mainSizer->Add( m_askButton, 0, wxALIGN_CENTER_HORIZONTAL | wxTOP, 10 );

    // --- answer: the primary content, so it takes the lion's share of the height
    m_responseLabel = new SYNTH_LABEL( m_mainPanel, wxID_ANY, wxT( "ANSWER" ) );
    m_responseLabel->SetForegroundColour( SYNTH_YELLOW );
    mainSizer->Add( m_responseLabel, 0, wxLEFT | wxRIGHT | wxTOP, MARGIN );

    m_responseOutput = new wxTextCtrl( m_mainPanel, wxID_ANY, wxEmptyString, wxDefaultPosition,
                                       wxDefaultSize, wxTE_MULTILINE | wxTE_READONLY | wxBORDER_SIMPLE );
    m_responseOutput->SetBackgroundColour( wxColour( 10, 3, 20 ) );
    m_responseOutput->SetForegroundColour( wxColour( 0, 255, 180 ) );
    wxFont monoFont( 10, wxFONTFAMILY_TELETYPE, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_NORMAL );
    m_responseOutput->SetFont( monoFont );
    // Proportion 4 against the question's 1: you read far more than you type, and the
    // answer is what the dialog is for.
    mainSizer->Add( m_responseOutput, 4, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, MARGIN );

    // --- action bar. Actions on the answer sit left, the way out sits right, which is
    //     where a dialog's dismissing button is conventionally looked for.
    wxBoxSizer* respActionsSizer = new wxBoxSizer( wxHORIZONTAL );
    NEON_BUTTON* copyRespBtn = new NEON_BUTTON( m_mainPanel, wxID_ANY, wxT( "COPY" ), SYNTH_CYAN );
    NEON_BUTTON* clearBtn = new NEON_BUTTON( m_mainPanel, wxID_ANY, wxT( "CLEAR" ), SYNTH_YELLOW );
    copyRespBtn->SetToolTip( wxT( "Copy the answer to the clipboard" ) );
    clearBtn->SetToolTip( wxT( "Clear the question and the answer" ) );
    respActionsSizer->Add( copyRespBtn, 0, wxRIGHT | wxEXPAND, 6 );
    respActionsSizer->Add( clearBtn, 0, wxEXPAND );
    respActionsSizer->AddStretchSpacer();

    copyRespBtn->Bind( wxEVT_BUTTON, [this]( wxCommandEvent& )
    {
        wxString txt = m_responseOutput ? m_responseOutput->GetValue() : wxEmptyString;
        if( txt.IsEmpty() )
            return;

        if( wxTheClipboard->Open() )
        {
            wxTheClipboard->SetData( new wxTextDataObject( txt ) );
            wxTheClipboard->Close();
            m_statusIndicator->SetStatus( AI_STATUS_INDICATOR::SUCCESS, wxT( "COPIED" ) );
        }
    } );

    clearBtn->Bind( wxEVT_BUTTON, [this]( wxCommandEvent& )
    {
        if( m_questionInput )
            m_questionInput->Clear();
        if( m_responseOutput )
            m_responseOutput->Clear();

        m_statusIndicator->SetStatus( AI_STATUS_INDICATOR::READY );
        m_progressBar->SetIndeterminate( false );
        m_progressBar->SetProgress( 0 );
    } );

    // "DISCONNECT" implied severing something; nothing is connected. It closes the window.
    m_closeButton = new NEON_BUTTON( m_mainPanel, wxID_CLOSE, wxT( "CLOSE" ), SYNTH_PURPLE );
    respActionsSizer->Add( m_closeButton, 0, wxEXPAND );
    mainSizer->Add( respActionsSizer, 0, wxEXPAND | wxALL, MARGIN );

    // Ctrl+Enter sends, matching every other composer the user already knows. Without it
    // the only way to ask is a mouse trip to a button below the box you are typing in.
    m_questionInput->Bind( wxEVT_KEY_DOWN, [this]( wxKeyEvent& aEvent )
    {
        if( aEvent.GetKeyCode() == WXK_RETURN && aEvent.ControlDown() )
        {
            wxCommandEvent evt( wxEVT_BUTTON, m_askButton->GetId() );
            OnAskButtonClick( evt );
            return;
        }

        aEvent.Skip();
    } );

    m_mainPanel->SetSizer( mainSizer );
    Layout();
    Centre( wxBOTH );

    m_animTimer = new wxTimer( this );
    Bind( wxEVT_TIMER, &DIALOG_ASK_GEMINI::OnAnimationTimer, this );
    m_animTimer->Start( 100 );  // Reduced from 50ms to 100ms to prevent flicker

    Bind( wxEVT_BUTTON, &DIALOG_ASK_GEMINI::OnAskButtonClick, this, m_askButton->GetId() );
    Bind( wxEVT_BUTTON, &DIALOG_ASK_GEMINI::OnCloseButtonClick, this, m_closeButton->GetId() );
    Bind( wxEVT_BUTTON, &DIALOG_ASK_GEMINI::OnQuickQuestion, this, m_btnAnalyze->GetId() );
    Bind( wxEVT_BUTTON, &DIALOG_ASK_GEMINI::OnQuickQuestion, this, m_btnSuggest->GetId() );
    Bind( wxEVT_BUTTON, &DIALOG_ASK_GEMINI::OnQuickQuestion, this, m_btnExplain->GetId() );
}

DIALOG_ASK_GEMINI::~DIALOG_ASK_GEMINI()
{
    if( m_alive )
        m_alive->store( false );
    m_requestToken++;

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

    // Animate new UI components
    m_statusIndicator->SetAnimationPhase( m_animPhase );
    m_progressBar->SetAnimationPhase( m_animPhase );
}

void DIALOG_ASK_GEMINI::OnNeonButtonClick( wxMouseEvent& aEvent ) { aEvent.Skip(); }
void DIALOG_ASK_GEMINI::ApplySynthwaveTheme() { }
void DIALOG_ASK_GEMINI::UpdateAnimations() { }


wxString DIALOG_ASK_GEMINI::CaptureSchematicImage()
{
    SCH_SCREEN* screen = m_parent->GetScreen();
    if( !screen ) return wxEmptyString;

    wxRect drawArea;
    VECTOR2I pageSize = m_parent->GetPageSizeIU();
    drawArea.SetSize( wxSize( pageSize.x, pageSize.y ) );

    double ppi = 150;
    double inch2Iu = 1000.0 * schIUScale.IU_PER_MILS;
    double scale = ppi / inch2Iu;
    wxSize dcsize = drawArea.GetSize();

    int maxdim = std::max( dcsize.x, dcsize.y );
    const int maxbitmapsize = 2000;
    while( int( maxdim * scale ) > maxbitmapsize ) { ppi = ppi / 1.5; scale = ppi / inch2Iu; }

    dcsize.x *= scale;
    dcsize.y *= scale;

    VECTOR2I tmp_startvisu = screen->m_StartVisu;
    VECTOR2I old_org = screen->m_DrawOrg;
    screen->m_DrawOrg.x = screen->m_DrawOrg.y = 0;
    screen->m_StartVisu.x = screen->m_StartVisu.y = 0;

    wxMemoryDC dc;
    wxBitmap image( dcsize );
    dc.SelectObject( image );
    dc.SetBackground( *wxWHITE_BRUSH );
    dc.Clear();

    GRResetPenAndBrush( &dc );
    GRForceBlackPen( false );
    dc.SetUserScale( scale, scale );

    SCH_RENDER_SETTINGS* cfg = m_parent->GetRenderSettings();
    cfg->SetPrintDC( &dc );
    cfg->SetLayerColor( LAYER_DRAWINGSHEET, cfg->GetLayerColor( LAYER_SCHEMATIC_DRAWINGSHEET ) );

    // KiCad 10 removed SCH_EDIT_FRAME::PrintPage; single-page rendering now lives on
    // SCH_PRINTOUT. This mirrors SCH_EDIT_FRAME::DrawCurrentSheetToClipboard in
    // eeschema/sheet.cpp - the printout applies its own scaling, so reset the DC scale
    // first, and aForPrinting is false because we are drawing into a wxMemoryDC.
    dc.SetUserScale( 1.0, 1.0 );
    SCH_PRINTOUT printout( m_parent, wxEmptyString );
    printout.PrintPage( m_parent->GetScreen(), &dc, false );

    dc.SelectObject( wxNullBitmap );
    screen->m_DrawOrg = old_org;
    screen->m_StartVisu = tmp_startvisu;
    GRForceBlackPen( false );

    wxImage img = image.ConvertToImage();
    wxMemoryOutputStream memStream;
    img.SaveFile( memStream, wxBITMAP_TYPE_PNG );

    wxMemoryInputStream inStream( memStream );
    size_t size = memStream.GetSize();
    wxMemoryBuffer buffer( size );
    inStream.Read( buffer.GetData(), size );
    buffer.SetDataLen( size );

    return wxBase64Encode( buffer );
}


wxString DIALOG_ASK_GEMINI::GetSchematicContext()
{
    AI_CONTEXT::SCOPE scope = AI_CONTEXT::SCOPE::CURRENT_SHEET;
    if( m_aiContextPanel )
        scope = m_aiContextPanel->GetScope();

    return AI_CONTEXT::BuildContext( m_parent, scope );
}


void DIALOG_ASK_GEMINI::OnQuickQuestion( wxCommandEvent& aEvent )
{
    wxString question;
    int id = aEvent.GetId();

    if( id == m_btnAnalyze->GetId() )
        question = wxT( "Looking at this schematic image and the component list, please analyze this circuit. What is its purpose? Identify the main functional blocks. Are there any potential issues, missing components, or design concerns?" );
    else if( id == m_btnSuggest->GetId() )
        question = wxT( "Based on this schematic image and component information, what improvements or optimizations would you suggest? Consider: component selection, missing protection circuits, layout considerations, and best practices for reliability." );
    else if( id == m_btnExplain->GetId() )
        question = wxT( "Looking at this schematic image, please explain what each component does and how they work together. Trace the signal flow and explain the circuit operation step by step." );

    m_questionInput->SetValue( question );
    wxCommandEvent evt;
    OnAskButtonClick( evt );
}

void DIALOG_ASK_GEMINI::OnAskButtonClick( wxCommandEvent& aEvent )
{
    if( m_queryInProgress )
    {
        // Soft-cancel: we cannot abort the HTTP call, but we ignore its result.
        m_requestToken++;
        m_queryInProgress = false;

        m_statusIndicator->SetStatus( AI_STATUS_INDICATOR::WARNING, wxT( "CANCELED" ) );
        m_progressBar->SetIndeterminate( false );
        m_progressBar->SetProgress( 0 );

        if( m_askButton )
            m_askButton->SetLabel( wxT( ">> TRANSMIT <<" ) );

        if( m_btnAnalyze ) m_btnAnalyze->SetEnabled( true );
        if( m_btnSuggest ) m_btnSuggest->SetEnabled( true );
        if( m_btnExplain ) m_btnExplain->SetEnabled( true );

        if( m_aiProviderPanel )
            m_aiProviderPanel->SetControlsEnabled( true );
        if( m_aiContextPanel )
            m_aiContextPanel->SetControlsEnabled( true );

        return;
    }

    wxString question = m_questionInput->GetValue().Trim();
    if( question.IsEmpty() )
    {
        m_statusIndicator->SetStatus( AI_STATUS_INDICATOR::WARNING, wxT( "ENTER A QUESTION" ) );
        wxMessageBox( wxT( "Please enter a question." ), wxT( "AI Assistant" ), wxOK | wxICON_INFORMATION, this );
        return;
    }

    AI_PROVIDER_MANAGER& mgr = AI_PROVIDER_MANAGER::Instance();
    auto provider = mgr.GetCurrentProvider();

    if( !provider )
    {
        m_statusIndicator->SetStatus( AI_STATUS_INDICATOR::ERROR_STATUS, wxT( "NO PROVIDER" ) );
        m_responseOutput->SetValue( wxT( "Error: No AI provider configured." ) );
        return;
    }

    if( !provider->IsConfigured() )
    {
        m_statusIndicator->SetStatus( AI_STATUS_INDICATOR::ERROR_STATUS, wxT( "NOT CONFIGURED" ) );
        m_responseOutput->SetValue( wxString::Format(
                wxT( "Error: %s is not configured.\n\nClick CONFIG to enter your API key." ),
                provider->GetName() ) );
        return;
    }


    if( m_aiProviderPanel )
        m_aiProviderPanel->SetControlsEnabled( false );
    if( m_aiContextPanel )
        m_aiContextPanel->SetControlsEnabled( false );

    wxString providerName = provider->GetName();

    // Capture (main thread)
    m_statusIndicator->SetStatus( AI_STATUS_INDICATOR::WORKING, wxT( "CAPTURING SCHEMATIC" ) );
    m_progressBar->SetIndeterminate( true );
    m_responseOutput->SetValue( wxT( ">> CAPTURING SCHEMATIC IMAGE...\n" ) );

    if( m_btnAnalyze ) m_btnAnalyze->SetEnabled( false );
    if( m_btnSuggest ) m_btnSuggest->SetEnabled( false );
    if( m_btnExplain ) m_btnExplain->SetEnabled( false );

    if( m_askButton )
        m_askButton->SetLabel( wxT( "CANCEL" ) );

    m_queryInProgress = true;
    std::uint64_t token = ++m_requestToken;
    std::shared_ptr<std::atomic<bool>> alive = m_alive;

    wxYield();

    if( token != m_requestToken.load() )
        return;

    wxString imageBase64 = CaptureSchematicImage();
    wxString schematicContext = GetSchematicContext();

    wxString fullPrompt = AI_CONTEXT::EngineeringPreamble();
    fullPrompt += wxT( "You are given an image of the schematic and the component data "
                       "extracted from it. Use both.\n\n" );
    fullPrompt += schematicContext;
    fullPrompt += wxT( "\n\nUSER QUESTION:\n" );
    fullPrompt += question;

    // Query (background thread)
    m_statusIndicator->SetStatus( AI_STATUS_INDICATOR::WORKING,
                                 wxString::Format( wxT( "QUERYING %s" ), providerName.Upper() ) );
    m_responseOutput->SetValue( wxString::Format(
            wxT( ">> TRANSMITTING TO %s...\n\n[STANDBY FOR RESPONSE]" ),
            providerName.Upper() ) );
    wxYield();

    if( token != m_requestToken.load() )
        return;

    std::thread( [this, alive, token, provider, providerName, fullPrompt, imageBase64]()
    {
        AI_RESPONSE response;
        if( !imageBase64.IsEmpty() && provider->SupportsVision() )
            response = provider->QueryWithImage( fullPrompt, imageBase64, wxT( "image/png" ) );
        else
            response = provider->Query( fullPrompt );

        bool ok = response.success;
        wxString result;

        if( ok )
        {
            result = response.text;
            if( response.inputTokens > 0 || response.outputTokens > 0 )
            {
                result += wxString::Format( wxT( "\n\n---\n[Tokens: %d in / %d out]" ),
                                            response.inputTokens, response.outputTokens );
            }
        }
        else
        {
            result = wxString::Format( wxT( "Error from %s:\n%s" ), providerName, response.error );
        }

        wxTheApp->CallAfter( [this, alive, token, ok, result]()
        {
            if( !alive || !alive->load() )
                return;

            if( token != m_requestToken.load() )
                return; // canceled/superseded

            m_queryInProgress = false;

            if( m_aiProviderPanel )
                m_aiProviderPanel->SetControlsEnabled( true );

            if( m_aiContextPanel )
                m_aiContextPanel->SetControlsEnabled( true );

            if( m_askButton )
                m_askButton->SetLabel( wxT( ">> TRANSMIT <<" ) );

            m_progressBar->SetIndeterminate( false );
            m_progressBar->SetProgress( ok ? 100 : 0 );

            m_statusIndicator->SetStatus( ok ? AI_STATUS_INDICATOR::SUCCESS
                                            : AI_STATUS_INDICATOR::ERROR_STATUS,
                                         ok ? wxT( "RESPONSE RECEIVED" ) : wxT( "ERROR" ) );

            m_responseOutput->SetValue( result );

            if( m_btnAnalyze ) m_btnAnalyze->SetEnabled( true );
            if( m_btnSuggest ) m_btnSuggest->SetEnabled( true );
            if( m_btnExplain ) m_btnExplain->SetEnabled( true );
        } );
    } ).detach();
}


void DIALOG_ASK_GEMINI::OnCloseButtonClick( wxCommandEvent& aEvent )
{
    EndModal( wxID_CLOSE );
}


#if 0
// Legacy direct-Gemini implementation + old provider UI handlers.
// Superseded by AI_PROVIDER framework and shared panels.
wxString DIALOG_ASK_GEMINI::QueryGeminiWithImage( const wxString& aQuestion, const wxString& aImageBase64 )
{
    wxString schematicContext = GetSchematicContext();

    wxString fullPrompt = AI_CONTEXT::EngineeringPreamble();
    fullPrompt += wxT( "You are given an image of the schematic and the component "
                       "data extracted from it. Use both.\n\n" );
    fullPrompt += schematicContext;
    fullPrompt += wxT( "\n\nUSER QUESTION:\n" );
    fullPrompt += aQuestion;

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


// ============================================================================
// Multi-Provider Support Methods
// ============================================================================

void DIALOG_ASK_GEMINI::PopulateProviders()
{
    m_providerChoice->Clear();

    AI_PROVIDER_MANAGER& mgr = AI_PROVIDER_MANAGER::Instance();
    auto providers = mgr.GetAvailableProviders();

    int currentIdx = 0;
    int idx = 0;
    AI_PROVIDER_TYPE currentType = mgr.GetCurrentType();

    for( const auto& [type, name] : providers )
    {
        m_providerChoice->Append( name, new wxStringClientData( wxString::Format( wxT( "%d" ), static_cast<int>( type ) ) ) );
        if( type == currentType )
            currentIdx = idx;
        idx++;
    }

    if( m_providerChoice->GetCount() > 0 )
        m_providerChoice->SetSelection( currentIdx );
}


void DIALOG_ASK_GEMINI::PopulateModels()
{
    m_modelChoice->Clear();

    AI_PROVIDER_MANAGER& mgr = AI_PROVIDER_MANAGER::Instance();
    auto provider = mgr.GetCurrentProvider();

    if( !provider )
        return;

    auto models = provider->GetAvailableModels();
    wxString currentModel = provider->GetConfig().model;
    if( currentModel.IsEmpty() )
        currentModel = provider->GetDefaultModel();

    int currentIdx = 0;
    int idx = 0;

    for( const wxString& model : models )
    {
        m_modelChoice->Append( model );
        if( model == currentModel )
            currentIdx = idx;
        idx++;
    }

    if( m_modelChoice->GetCount() > 0 )
        m_modelChoice->SetSelection( currentIdx );
}


void DIALOG_ASK_GEMINI::UpdateProviderStatus()
{
    AI_PROVIDER_MANAGER& mgr = AI_PROVIDER_MANAGER::Instance();
    auto provider = mgr.GetCurrentProvider();

    if( !provider )
    {
        m_statusIndicator->SetStatus( AI_STATUS_INDICATOR::WARNING, wxT( "NO PROVIDER" ) );
        return;
    }

    bool configured = provider->IsConfigured();
    bool supportsVision = provider->SupportsVision();

    wxString status = provider->GetName();
    status += wxT( " | " );

    if( configured )
    {
        status += wxT( "CONFIGURED" );
        if( supportsVision )
            status += wxT( " | VISION" );
        m_statusIndicator->SetStatus( AI_STATUS_INDICATOR::READY, status );
    }
    else
    {
        status += wxT( "API KEY NEEDED" );
        m_statusIndicator->SetStatus( AI_STATUS_INDICATOR::WARNING, status );
    }
}


void DIALOG_ASK_GEMINI::OnProviderChanged( wxCommandEvent& aEvent )
{
    int sel = m_providerChoice->GetSelection();
    if( sel == wxNOT_FOUND )
        return;

    wxStringClientData* data = static_cast<wxStringClientData*>( m_providerChoice->GetClientObject( sel ) );
    if( !data )
        return;

    long typeVal;
    if( !data->GetData().ToLong( &typeVal ) )
        return;

    AI_PROVIDER_TYPE type = static_cast<AI_PROVIDER_TYPE>( typeVal );
    AI_PROVIDER_MANAGER& mgr = AI_PROVIDER_MANAGER::Instance();
    mgr.SetCurrentProvider( type );

    // Persist it. Without this the dropdown only changed the provider for the current
    // session and the choice was silently forgotten on the next launch, so switching
    // between Claude and a local model meant hand-editing ai_providers.ini.
    // OnModelChanged already saves; this path did not.
    mgr.SaveSettings();

    PopulateModels();
    UpdateProviderStatus();
}


void DIALOG_ASK_GEMINI::OnModelChanged( wxCommandEvent& aEvent )
{
    int sel = m_modelChoice->GetSelection();
    if( sel == wxNOT_FOUND )
        return;

    wxString model = m_modelChoice->GetString( sel );

    AI_PROVIDER_MANAGER& mgr = AI_PROVIDER_MANAGER::Instance();
    auto provider = mgr.GetCurrentProvider();

    if( provider )
    {
        AI_PROVIDER_CONFIG cfg = provider->GetConfig();
        cfg.model = model;
        provider->Configure( cfg );
        mgr.SaveSettings();
    }

    UpdateProviderStatus();
}


void DIALOG_ASK_GEMINI::OnSettingsClick( wxCommandEvent& aEvent )
{
    AI_PROVIDER_MANAGER& mgr = AI_PROVIDER_MANAGER::Instance();
    auto provider = mgr.GetCurrentProvider();

    if( !provider )
    {
        wxMessageBox( wxT( "No provider selected." ), wxT( "Settings" ), wxOK | wxICON_WARNING, this );
        return;
    }

    AI_PROVIDER_CONFIG cfg = provider->GetConfig();
    AI_PROVIDER_TYPE currentType = mgr.GetCurrentType();

    // Different dialog for Ollama (endpoint) vs others (API key)
    if( currentType == AI_PROVIDER_TYPE::OLLAMA )
    {
        wxString endpoint = wxGetTextFromUser(
            wxT( "Enter Ollama server endpoint:\n(e.g., http://localhost:11434)" ),
            wxT( "Ollama Configuration" ),
            cfg.apiEndpoint.IsEmpty() ? wxT( "http://localhost:11434" ) : cfg.apiEndpoint,
            this );

        if( !endpoint.IsEmpty() )
        {
            cfg.apiEndpoint = endpoint;
            provider->Configure( cfg );
            mgr.SaveSettings();
            UpdateProviderStatus();
        }
    }
    else
    {
        wxString prompt = wxString::Format(
            wxT( "Enter your %s API key:\n\n(Keys are stored locally in your KiCad config)" ),
            provider->GetName() );

        wxString apiKey = wxGetTextFromUser( prompt, wxT( "API Key Configuration" ),
                                              cfg.apiKey, this );

        if( !apiKey.IsEmpty() )
        {
            cfg.apiKey = apiKey;
            provider->Configure( cfg );
            mgr.SaveSettings();
            UpdateProviderStatus();
        }
    }
}

#endif // 0

wxString DIALOG_ASK_GEMINI::QueryAI( const wxString& aQuestion, const wxString& aImageBase64 )
{
    AI_PROVIDER_MANAGER& mgr = AI_PROVIDER_MANAGER::Instance();
    auto provider = mgr.GetCurrentProvider();

    if( !provider )
        return wxT( "Error: No AI provider configured." );

    if( !provider->IsConfigured() )
    {
        return wxString::Format(
            wxT( "Error: %s is not configured.\n\nClick the CONFIG button to enter your API key." ),
            provider->GetName() );
    }

    // Build the full prompt with schematic context
    wxString schematicContext = GetSchematicContext();

    wxString fullPrompt = AI_CONTEXT::EngineeringPreamble();
    fullPrompt += wxT( "You are given an image of the schematic and the component "
                       "data extracted from it. Use both.\n\n" );
    fullPrompt += schematicContext;
    fullPrompt += wxT( "\n\nUSER QUESTION:\n" );
    fullPrompt += aQuestion;

    // Query the provider
    AI_RESPONSE response;
    if( !aImageBase64.IsEmpty() && provider->SupportsVision() )
    {
        response = provider->QueryWithImage( fullPrompt, aImageBase64, wxT( "image/png" ) );
    }
    else
    {
        // Fall back to text-only if no image or no vision support
        response = provider->Query( fullPrompt );
    }

    if( response.success )
    {
        wxString result = response.text;
        if( response.inputTokens > 0 || response.outputTokens > 0 )
        {
            result += wxString::Format( wxT( "\n\n---\n[Tokens: %d in / %d out]" ),
                                         response.inputTokens, response.outputTokens );
        }
        return result;
    }
    else
    {
        return wxString::Format( wxT( "Error from %s:\n%s" ), provider->GetName(), response.error );
    }
}
