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
    wxSize size = GetClientSize();
    int width = size.GetWidth();
    int height = size.GetHeight();

    // Safety check: avoid painting on zero-sized or very small window
    if( width < 10 || height < 10 )
    {
        dc.SetBackground( wxBrush( wxColour( 13, 2, 33 ) ) );
        dc.Clear();
        return;
    }
    int centerX = width / 2;

    // Horizon line at 55% from top (gives more sky for the sunset)
    int horizonY = std::max( 1, static_cast<int>( height * 0.55f ) );

    // =========================================================================
    // SKY GRADIENT - Deep purple at top, warm sunset colors at horizon
    // =========================================================================
    for( int y = 0; y < horizonY; y++ )
    {
        float ratio = static_cast<float>( y ) / static_cast<float>( horizonY );

        // Create a multi-stop gradient: deep purple -> magenta -> orange -> yellow at horizon
        int r, g, b;
        if( ratio < 0.4f )
        {
            // Top section: deep purple to magenta
            float t = ratio / 0.4f;
            r = static_cast<int>( 13 + ( 80 - 13 ) * t );      // 13 -> 80
            g = static_cast<int>( 2 + ( 10 - 2 ) * t );        // 2 -> 10
            b = static_cast<int>( 33 + ( 90 - 33 ) * t );      // 33 -> 90
        }
        else if( ratio < 0.7f )
        {
            // Middle section: magenta to warm orange/pink
            float t = ( ratio - 0.4f ) / 0.3f;
            r = static_cast<int>( 80 + ( 255 - 80 ) * t );     // 80 -> 255
            g = static_cast<int>( 10 + ( 80 - 10 ) * t );      // 10 -> 80
            b = static_cast<int>( 90 + ( 120 - 90 ) * t );     // 90 -> 120
        }
        else
        {
            // Near horizon: orange/pink to golden yellow
            float t = ( ratio - 0.7f ) / 0.3f;
            r = 255;                                            // stay at 255
            g = static_cast<int>( 80 + ( 180 - 80 ) * t );     // 80 -> 180
            b = static_cast<int>( 120 + ( 50 - 120 ) * t );    // 120 -> 50
        }
        dc.SetPen( wxPen( wxColour( r, g, b ) ) );
        dc.DrawLine( 0, y, width, y );
    }

    // =========================================================================
    // LARGE SUNSET SUN - Positioned at horizon, half visible
    // =========================================================================
    int sunRadius = std::max( 1, static_cast<int>( std::min( width, height ) * 0.25f ) );  // 25% of smaller dimension
    int sunCenterY = horizonY + sunRadius / 4;  // Sun center slightly below horizon (mostly visible)

    // Sun outer glow (large, faint)
    for( int r = sunRadius + 60; r > sunRadius; r -= 3 )
    {
        int alpha = static_cast<int>( 40 * ( 1.0f - static_cast<float>( r - sunRadius ) / 60.0f ) );
        dc.SetBrush( *wxTRANSPARENT_BRUSH );
        dc.SetPen( wxPen( wxColour( 255, 200, 100, alpha ), 2 ) );
        dc.DrawCircle( centerX, sunCenterY, r );
    }

    // Sun body - gradient from yellow center to orange/red edge
    for( int r = sunRadius; r > 0; r -= 2 )
    {
        float sunRatio = static_cast<float>( r ) / static_cast<float>( sunRadius );
        // Yellow center -> Orange -> Red/pink at edges
        int sr = 255;
        int sg = static_cast<int>( 220 - 140 * ( 1.0f - sunRatio ) );  // 220 at center -> 80 at edge
        int sb = static_cast<int>( 80 * sunRatio );                    // 80 at center -> 0 at edge
        dc.SetBrush( wxBrush( wxColour( sr, sg, sb ) ) );
        dc.SetPen( *wxTRANSPARENT_PEN );
        dc.DrawCircle( centerX, sunCenterY, r );
    }

    // Classic synthwave sun stripes (horizontal lines through the sun)
    dc.SetPen( wxPen( wxColour( 13, 2, 33 ), 4 ) );  // Dark purple stripes
    int numStripes = 6;
    int stripeSpacing = sunRadius / ( numStripes + 1 );
    for( int i = 1; i <= numStripes; i++ )
    {
        int stripeY = sunCenterY - sunRadius + i * stripeSpacing * 2;
        // Only draw stripe if it's within the sun circle and above horizon
        if( stripeY > sunCenterY - sunRadius && stripeY < horizonY )
        {
            // Calculate stripe width at this Y position
            int dy = abs( stripeY - sunCenterY );
            if( dy < sunRadius )
            {
                int halfWidth = static_cast<int>( sqrt( static_cast<float>( sunRadius * sunRadius - dy * dy ) ) );
                dc.DrawLine( centerX - halfWidth, stripeY, centerX + halfWidth, stripeY );
            }
        }
    }

    // =========================================================================
    // GROUND / GRID AREA - Dark purple gradient below horizon
    // =========================================================================
    int groundHeight = std::max( 1, height - horizonY );  // Prevent division by zero
    for( int y = horizonY; y < height; y++ )
    {
        float ratio = static_cast<float>( y - horizonY ) / static_cast<float>( groundHeight );
        // Dark purple that gets darker toward the bottom
        int r = static_cast<int>( 40 - 30 * ratio );   // 40 -> 10
        int g = static_cast<int>( 10 - 8 * ratio );    // 10 -> 2
        int b = static_cast<int>( 60 - 40 * ratio );   // 60 -> 20
        dc.SetPen( wxPen( wxColour( r, g, b ) ) );
        dc.DrawLine( 0, y, width, y );
    }

    // =========================================================================
    // STATIC PERSPECTIVE GRID (no animation)
    // =========================================================================

    // Horizontal grid lines (static, with perspective spacing)
    for( int i = 1; i <= 15; i++ )
    {
        float perspectiveFactor = static_cast<float>( i ) / 15.0f;
        // Exponential spacing for better perspective effect
        float expFactor = perspectiveFactor * perspectiveFactor;
        int y = horizonY + static_cast<int>( ( height - horizonY ) * expFactor );

        if( y < height )
        {
            // Lines fade with distance (stronger near viewer)
            int alpha = static_cast<int>( 30 + 100 * expFactor );
            dc.SetPen( wxPen( wxColour( 255, 41, 117, alpha ), 1 ) );  // Neon pink
            dc.DrawLine( 0, y, width, y );
        }
    }

    // Vertical grid lines (converging at horizon center)
    int numVerticals = 20;
    for( int i = -numVerticals / 2; i <= numVerticals / 2; i++ )
    {
        // Spacing at bottom of screen
        int bottomX = centerX + i * ( width / numVerticals );
        // All lines converge at center of horizon
        int topX = centerX;

        // Skip the center line (it would be a point)
        if( i != 0 )
        {
            int alpha = 50 - abs( i ) * 2;  // Fade toward edges
            if( alpha > 10 )
            {
                dc.SetPen( wxPen( wxColour( 0, 255, 255, alpha ), 1 ) );  // Neon cyan
                dc.DrawLine( topX, horizonY, bottomX, height );
            }
        }
    }

    // =========================================================================
    // HORIZON GLOW LINE
    // =========================================================================
    // Bright cyan/pink glow at the horizon
    for( int i = 3; i >= 0; i-- )
    {
        int alpha = 40 + ( 3 - i ) * 30;
        dc.SetPen( wxPen( wxColour( 255, 100, 200, alpha ), i + 1 ) );
        dc.DrawLine( 0, horizonY + i, width, horizonY + i );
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
        DIALOG_SHIM( aParent, wxID_ANY, wxT( "AI SCHEMATIC ASSISTANT" ), wxDefaultPosition,
                     wxSize( 750, 700 ), wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER ),
        m_parent( aParent ),
        m_animPhase( 0.0f ),
        m_scanlinePos( 0 )
{
    m_alive = std::make_shared<std::atomic<bool>>( true );
    m_requestToken = 0;
    m_queryInProgress = false;

    SetSizeHints( wxSize( 600, 550 ), wxDefaultSize );
    m_mainPanel = new SYNTHWAVE_PANEL( this );

    wxBoxSizer* dialogSizer = new wxBoxSizer( wxVERTICAL );
    dialogSizer->Add( m_mainPanel, 1, wxEXPAND );
    SetSizer( dialogSizer );

    wxBoxSizer* mainSizer = new wxBoxSizer( wxVERTICAL );

    m_titleLabel = new SYNTH_LABEL( m_mainPanel, wxID_ANY, wxT( "AI SCHEMATIC ASSISTANT" ) );
    wxFont titleFont = m_titleLabel->GetFont();
    titleFont.SetPointSize( 18 );
    titleFont.SetWeight( wxFONTWEIGHT_BOLD );
    m_titleLabel->SetFont( titleFont );
    m_titleLabel->SetForegroundColour( SYNTH_CYAN );
    mainSizer->Add( m_titleLabel, 0, wxALL | wxALIGN_CENTER_HORIZONTAL, 15 );

    m_descLabel = new SYNTH_LABEL( m_mainPanel, wxID_ANY, wxT( "[ MULTI-MODEL VISION ENABLED ]" ) );
    m_descLabel->SetForegroundColour( SYNTH_PINK );
    mainSizer->Add( m_descLabel, 0, wxBOTTOM | wxALIGN_CENTER_HORIZONTAL, 10 );

    // Shared provider + context panels
    m_aiProviderPanel = new PANEL_AI_PROVIDER( m_mainPanel );
    mainSizer->Add( m_aiProviderPanel, 0, wxALIGN_CENTER_HORIZONTAL | wxBOTTOM, 8 );

    m_aiContextPanel = new PANEL_AI_CONTEXT( m_mainPanel );
    mainSizer->Add( m_aiContextPanel, 0, wxALIGN_CENTER_HORIZONTAL | wxBOTTOM, 10 );

    // Status indicator (new component)
    m_statusIndicator = new AI_STATUS_INDICATOR( m_mainPanel );
    m_statusIndicator->SetStatus( AI_STATUS_INDICATOR::READY );
    mainSizer->Add( m_statusIndicator, 0, wxALIGN_CENTER_HORIZONTAL | wxBOTTOM, 8 );

    // Progress bar (new component)
    m_progressBar = new AI_PROGRESS_BAR( m_mainPanel, AI_COLORS::NEON_CYAN );
    m_progressBar->SetProgress( 0 );
    mainSizer->Add( m_progressBar, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 15 );

    // Quick action buttons
    wxBoxSizer* quickSizer = new wxBoxSizer( wxHORIZONTAL );
    m_btnAnalyze = new NEON_BUTTON( m_mainPanel, wxID_ANY, wxT( "ANALYZE" ), SYNTH_PINK );
    m_btnSuggest = new NEON_BUTTON( m_mainPanel, wxID_ANY, wxT( "SUGGEST" ), SYNTH_CYAN );
    m_btnExplain = new NEON_BUTTON( m_mainPanel, wxID_ANY, wxT( "EXPLAIN" ), SYNTH_PURPLE );
    quickSizer->Add( m_btnAnalyze, 1, wxALL | wxEXPAND, 5 );
    quickSizer->Add( m_btnSuggest, 1, wxALL | wxEXPAND, 5 );
    quickSizer->Add( m_btnExplain, 1, wxALL | wxEXPAND, 5 );
    mainSizer->Add( quickSizer, 0, wxEXPAND | wxLEFT | wxRIGHT, 15 );

    m_questionLabel = new SYNTH_LABEL( m_mainPanel, wxID_ANY, wxT( "> INPUT QUERY:" ) );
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

    m_responseLabel = new SYNTH_LABEL( m_mainPanel, wxID_ANY, wxT( "> AI RESPONSE:" ) );
    m_responseLabel->SetForegroundColour( SYNTH_YELLOW );
    mainSizer->Add( m_responseLabel, 0, wxLEFT | wxRIGHT, 15 );

    m_responseOutput = new wxTextCtrl( m_mainPanel, wxID_ANY, wxEmptyString, wxDefaultPosition,
                                       wxDefaultSize, wxTE_MULTILINE | wxTE_READONLY | wxBORDER_SIMPLE );
    m_responseOutput->SetBackgroundColour( wxColour( 10, 3, 20 ) );
    m_responseOutput->SetForegroundColour( wxColour( 0, 255, 180 ) );
    wxFont monoFont( 10, wxFONTFAMILY_TELETYPE, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_NORMAL );
    m_responseOutput->SetFont( monoFont );
    mainSizer->Add( m_responseOutput, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 15 );

    // Response actions
    wxBoxSizer* respActionsSizer = new wxBoxSizer( wxHORIZONTAL );
    NEON_BUTTON* copyRespBtn = new NEON_BUTTON( m_mainPanel, wxID_ANY, wxT( "COPY RESPONSE" ), SYNTH_CYAN );
    NEON_BUTTON* clearBtn = new NEON_BUTTON( m_mainPanel, wxID_ANY, wxT( "CLEAR" ), SYNTH_YELLOW );
    respActionsSizer->Add( copyRespBtn, 1, wxALL | wxEXPAND, 5 );
    respActionsSizer->Add( clearBtn, 1, wxALL | wxEXPAND, 5 );
    mainSizer->Add( respActionsSizer, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10 );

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

    m_closeButton = new NEON_BUTTON( m_mainPanel, wxID_CLOSE, wxT( "DISCONNECT" ), SYNTH_PURPLE );
    mainSizer->Add( m_closeButton, 0, wxALIGN_CENTER_HORIZONTAL | wxBOTTOM, 15 );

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

    wxString fullPrompt = wxT( "You are an expert electronics engineer and circuit designer assistant integrated into KiCad schematic editor. " );
    fullPrompt += wxT( "I am showing you an image of my schematic along with detailed component information.\n\n" );
    fullPrompt += wxT( "Please analyze the schematic IMAGE I am providing along with this text context:\n\n" );
    fullPrompt += schematicContext;
    fullPrompt += wxT( "\n\nUSER QUESTION:\n" );
    fullPrompt += question;
    fullPrompt += wxT( "\n\nPlease provide a detailed, helpful response based on what you see in the schematic image and the component information provided." );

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

    wxString fullPrompt = wxT( "You are an expert electronics engineer and circuit designer assistant integrated into KiCad schematic editor. " );
    fullPrompt += wxT( "I am showing you an image of my schematic along with detailed component information.\n\n" );
    fullPrompt += wxT( "Please analyze the schematic IMAGE I am providing along with this text context:\n\n" );
    fullPrompt += schematicContext;
    fullPrompt += wxT( "\n\nUSER QUESTION:\n" );
    fullPrompt += aQuestion;
    fullPrompt += wxT( "\n\nPlease provide a detailed, helpful response based on what you see in the schematic image and the component information provided." );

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
