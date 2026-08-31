/*
 * This program source code file is part of KiCad, a free EDA CAD application.
 *
 * Copyright The KiCad Developers, see AUTHORS.txt for contributors.
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, you may find one here:
 * http://www.gnu.org/licenses/old-licenses/gpl-2.0.html
 * or you may search the http://www.gnu.org website for the version 2 license,
 * or you may write to the Free Software Foundation, Inc.,
 * 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA
 */

#include <dialogs/dialog_design_review.h>
#include <dialogs/panel_ai_provider.h>
#include <dialogs/panel_ai_context.h>
#include <sch_edit_frame.h>
#include <printing/sch_printout.h>
#include <schematic.h>
#include <sch_screen.h>
#include <sch_symbol.h>
#include <sch_sheet.h>
#include <sch_sheet_path.h>
#include <sch_label.h>
#include <sch_text.h>
#include <wx/msgdlg.h>
#include <wx/app.h>
#include <wx/filedlg.h>
#include <wx/wfstream.h>
#include <wx/mstream.h>
#include <wx/base64.h>
#include <wx/dcmemory.h>
#include <wx/dcclient.h>
#include <wx/dcbuffer.h>
#include <wx/image.h>
#include <thread>

// Include curl after wx to avoid Windows macro conflicts
#include <curl/curl.h>
// Windows headers (via winsock2 from curl) define DrawText as DrawTextW - fix that
#ifdef DrawText
#undef DrawText
#endif


#include <nlohmann/json.hpp>
#include <ai/ai_provider.h>
#include <gal/graphics_abstraction_layer.h>
#include <sch_render_settings.h>
#include <gr_basic.h>
#include <base_screen.h>
#include <sch_painter.h>
#include <ai/ai_context.h>

using json = nlohmann::json;

static bool extractFirstJsonObject( const wxString& aText, json& aOut, wxString& aError )
{
    std::string utf8 = std::string( aText.ToUTF8().data() );

    size_t start = utf8.find( '{' );
    size_t end = utf8.rfind( '}' );

    if( start == std::string::npos || end == std::string::npos || end <= start )
    {
        aError = wxT( "No JSON object found in response." );
        return false;
    }

    std::string jsonStr = utf8.substr( start, end - start + 1 );

    try
    {
        aOut = json::parse( jsonStr );
        return true;
    }
    catch( const json::exception& e )
    {
        aError = wxString::Format( wxT( "Failed to parse JSON: %s" ), wxString::FromUTF8( e.what() ) );
        return false;
    }
}

// Synthwave colors
static const wxColour REV_DARK( 15, 5, 30 );
static const wxColour REV_PURPLE( 139, 0, 255 );
static const wxColour REV_PINK( 255, 0, 128 );
static const wxColour REV_CYAN( 0, 255, 255 );
static const wxColour REV_YELLOW( 255, 255, 0 );
static const wxColour REV_GREEN( 0, 255, 100 );
static const wxColour REV_ORANGE( 255, 165, 0 );
static const wxColour REV_GRID( 40, 20, 60 );

// Custom panel with synthwave background
class REV_SYNTHWAVE_PANEL : public wxPanel
{
public:
    REV_SYNTHWAVE_PANEL( wxWindow* parent ) : wxPanel( parent ), m_animPhase( 0.0f )
    {
        SetBackgroundStyle( wxBG_STYLE_PAINT );
        Bind( wxEVT_PAINT, &REV_SYNTHWAVE_PANEL::OnPaint, this );
    }

    void SetAnimationPhase( float phase ) { m_animPhase = phase; Refresh(); }

private:
    void OnPaint( wxPaintEvent& evt )
    {
        wxPaintDC dc( this );
        wxSize size = GetSize();
        int width = size.GetWidth();
        int height = size.GetHeight();
        int centerX = width / 2;

        // Horizon line at 55% from top
        int horizonY = (int)( height * 0.55f );

        // Sky gradient - deep purple to sunset colors
        for( int y = 0; y < horizonY; y++ )
        {
            float ratio = (float)y / (float)horizonY;
            int r, g, b;
            if( ratio < 0.4f )
            {
                float t = ratio / 0.4f;
                r = (int)( 13 + ( 80 - 13 ) * t );
                g = (int)( 2 + ( 10 - 2 ) * t );
                b = (int)( 33 + ( 90 - 33 ) * t );
            }
            else if( ratio < 0.7f )
            {
                float t = ( ratio - 0.4f ) / 0.3f;
                r = (int)( 80 + ( 255 - 80 ) * t );
                g = (int)( 10 + ( 80 - 10 ) * t );
                b = (int)( 90 + ( 120 - 90 ) * t );
            }
            else
            {
                float t = ( ratio - 0.7f ) / 0.3f;
                r = 255;
                g = (int)( 80 + ( 180 - 80 ) * t );
                b = (int)( 120 + ( 50 - 120 ) * t );
            }
            dc.SetPen( wxPen( wxColour( r, g, b ) ) );
            dc.DrawLine( 0, y, width, y );
        }

        // Large sunset sun
        int sunRadius = (int)( std::min( width, height ) * 0.25f );
        int sunCenterY = horizonY + sunRadius / 4;

        // Sun outer glow
        for( int r = sunRadius + 60; r > sunRadius; r -= 3 )
        {
            int alpha = (int)( 40 * ( 1.0f - (float)( r - sunRadius ) / 60.0f ) );
            dc.SetBrush( *wxTRANSPARENT_BRUSH );
            dc.SetPen( wxPen( wxColour( 255, 200, 100, alpha ), 2 ) );
            dc.DrawCircle( centerX, sunCenterY, r );
        }

        // Sun body gradient
        for( int r = sunRadius; r > 0; r -= 2 )
        {
            float sunRatio = (float)r / (float)sunRadius;
            int sr = 255;
            int sg = (int)( 220 - 140 * ( 1.0f - sunRatio ) );
            int sb = (int)( 80 * sunRatio );
            dc.SetBrush( wxBrush( wxColour( sr, sg, sb ) ) );
            dc.SetPen( *wxTRANSPARENT_PEN );
            dc.DrawCircle( centerX, sunCenterY, r );
        }

        // Sun stripes
        dc.SetPen( wxPen( wxColour( 13, 2, 33 ), 4 ) );
        int numStripes = 6;
        int stripeSpacing = sunRadius / ( numStripes + 1 );
        for( int i = 1; i <= numStripes; i++ )
        {
            int stripeY = sunCenterY - sunRadius + i * stripeSpacing * 2;
            if( stripeY > sunCenterY - sunRadius && stripeY < horizonY )
            {
                int dy = abs( stripeY - sunCenterY );
                if( dy < sunRadius )
                {
                    int halfWidth = (int)sqrt( (float)( sunRadius * sunRadius - dy * dy ) );
                    dc.DrawLine( centerX - halfWidth, stripeY, centerX + halfWidth, stripeY );
                }
            }
        }

        // Ground gradient
        for( int y = horizonY; y < height; y++ )
        {
            float ratio = (float)( y - horizonY ) / (float)( height - horizonY );
            int r = (int)( 40 - 30 * ratio );
            int g = (int)( 10 - 8 * ratio );
            int b = (int)( 60 - 40 * ratio );
            dc.SetPen( wxPen( wxColour( r, g, b ) ) );
            dc.DrawLine( 0, y, width, y );
        }

        // Static horizontal grid lines
        for( int i = 1; i <= 15; i++ )
        {
            float perspectiveFactor = (float)i / 15.0f;
            float expFactor = perspectiveFactor * perspectiveFactor;
            int y = horizonY + (int)( ( height - horizonY ) * expFactor );
            if( y < height )
            {
                int alpha = (int)( 30 + 100 * expFactor );
                dc.SetPen( wxPen( wxColour( 255, 41, 117, alpha ), 1 ) );
                dc.DrawLine( 0, y, width, y );
            }
        }

        // Static vertical grid lines
        int numVerticals = 20;
        for( int i = -numVerticals / 2; i <= numVerticals / 2; i++ )
        {
            int bottomX = centerX + i * ( width / numVerticals );
            if( i != 0 )
            {
                int alpha = 50 - abs( i ) * 2;
                if( alpha > 10 )
                {
                    dc.SetPen( wxPen( wxColour( 0, 255, 255, alpha ), 1 ) );
                    dc.DrawLine( centerX, horizonY, bottomX, height );
                }
            }
        }

        // Horizon glow
        for( int i = 3; i >= 0; i-- )
        {
            int alpha = 40 + ( 3 - i ) * 30;
            dc.SetPen( wxPen( wxColour( 255, 100, 200, alpha ), i + 1 ) );
            dc.DrawLine( 0, horizonY + i, width, horizonY + i );
        }
    }

    float m_animPhase;
};

// Neon-styled button
class REV_NEON_BUTTON : public wxPanel
{
public:
    REV_NEON_BUTTON( wxWindow* parent, wxWindowID id, const wxString& label,
                     const wxColour& glowColor = REV_ORANGE )
        : wxPanel( parent, id ), m_label( label ), m_glowColor( glowColor ),
          m_hover( false ), m_glowIntensity( 0.5f ), m_enabled( true )
    {
        SetMinSize( wxSize( 120, 40 ) );
        SetBackgroundStyle( wxBG_STYLE_PAINT );
        Bind( wxEVT_PAINT, &REV_NEON_BUTTON::OnPaint, this );
        Bind( wxEVT_ENTER_WINDOW, &REV_NEON_BUTTON::OnMouseEnter, this );
        Bind( wxEVT_LEAVE_WINDOW, &REV_NEON_BUTTON::OnMouseLeave, this );
        Bind( wxEVT_LEFT_DOWN, &REV_NEON_BUTTON::OnClick, this );
    }

    void SetGlowIntensity( float intensity ) { m_glowIntensity = intensity; Refresh(); }
    void SetEnabled( bool enabled ) { m_enabled = enabled; Refresh(); }

private:
    void OnPaint( wxPaintEvent& evt )
    {
        wxPaintDC dc( this );
        wxSize size = GetSize();

        dc.SetBrush( wxBrush( wxColour( 20, 10, 40 ) ) );
        dc.SetPen( *wxTRANSPARENT_PEN );
        dc.DrawRectangle( 0, 0, size.GetWidth(), size.GetHeight() );

        int glowAlpha = m_enabled ? (int)(m_glowIntensity * (m_hover ? 255 : 180)) : 60;

        for( int i = 3; i >= 0; i-- )
        {
            int alpha = glowAlpha / (i + 1);
            dc.SetPen( wxPen( wxColour( m_glowColor.Red(), m_glowColor.Green(), m_glowColor.Blue(), alpha ), i + 1 ) );
            dc.SetBrush( *wxTRANSPARENT_BRUSH );
            dc.DrawRoundedRectangle( i, i, size.GetWidth() - 2*i, size.GetHeight() - 2*i, 5 );
        }

        dc.SetFont( wxFont( 11, wxFONTFAMILY_SWISS, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_BOLD ) );
        wxColour textColor = m_enabled ? m_glowColor : wxColour( 80, 80, 80 );
        dc.SetTextForeground( textColor );
        wxSize textSize = dc.GetTextExtent( m_label );
        dc.DrawText( m_label, (size.GetWidth() - textSize.GetWidth()) / 2,
                    (size.GetHeight() - textSize.GetHeight()) / 2 );
    }

    void OnMouseEnter( wxMouseEvent& evt ) { m_hover = true; Refresh(); }
    void OnMouseLeave( wxMouseEvent& evt ) { m_hover = false; Refresh(); }
    void OnClick( wxMouseEvent& evt )
    {
        if( m_enabled )
        {
            wxCommandEvent event( wxEVT_BUTTON, GetId() );
            event.SetEventObject( this );
            ProcessWindowEvent( event );
        }
    }

    wxString  m_label;
    wxColour  m_glowColor;
    bool      m_hover;
    float     m_glowIntensity;
    bool      m_enabled;
};

// Transparent label for synthwave theme - TRUE transparency on Windows
class REV_SYNTH_LABEL : public wxWindow
{
public:
    REV_SYNTH_LABEL( wxWindow* parent, wxWindowID id, const wxString& label,
                     const wxPoint& pos = wxDefaultPosition, const wxSize& size = wxDefaultSize )
        : wxWindow( parent, id, pos, size, wxTRANSPARENT_WINDOW ),
          m_label( label ), m_foreground( *wxWHITE )
    {
        m_font = parent->GetFont();
        SetBackgroundStyle( wxBG_STYLE_PAINT );
        Bind( wxEVT_PAINT, &REV_SYNTH_LABEL::OnPaint, this );
        Bind( wxEVT_ERASE_BACKGROUND, &REV_SYNTH_LABEL::OnEraseBackground, this );
        InvalidateBestSize();
        SetMinSize( DoGetBestSize() );
    }

    void SetLabel( const wxString& label ) override { m_label = label; InvalidateBestSize(); SetMinSize( DoGetBestSize() ); Refresh(); }
    wxString GetLabel() const override { return m_label; }
    bool SetForegroundColour( const wxColour& col ) override { m_foreground = col; Refresh(); return true; }
    bool SetFont( const wxFont& font ) override { m_font = font; InvalidateBestSize(); SetMinSize( DoGetBestSize() ); Refresh(); return true; }
    wxFont GetFont() const { return m_font; }
    wxSize DoGetBestSize() const override
    {
        wxClientDC dc( const_cast<REV_SYNTH_LABEL*>( this ) );
        dc.SetFont( m_font );
        wxSize textSize = dc.GetTextExtent( m_label );
        return wxSize( textSize.GetWidth() + 4, textSize.GetHeight() + 4 );
    }

private:
    void OnPaint( wxPaintEvent& evt )
    {
        wxPaintDC dc( this );
        dc.SetBackgroundMode( wxTRANSPARENT );
        dc.SetFont( m_font );
        dc.SetTextForeground( m_foreground );
        dc.DrawText( m_label, 2, 2 );
    }
    void OnEraseBackground( wxEraseEvent& ) { /* Do nothing - key for transparency */ }

    wxString m_label;
    wxColour m_foreground;
    wxFont   m_font;
};

DIALOG_DESIGN_REVIEW::DIALOG_DESIGN_REVIEW( SCH_EDIT_FRAME* aParent ) :
        DIALOG_SHIM( aParent, wxID_ANY, wxT( "AI DESIGN REVIEW" ), wxDefaultPosition,
                     wxSize( 850, 750 ), wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER ),
        m_parent( aParent ),
        m_animPhase( 0.0f )
{
    SetSizeHints( wxSize( 650, 550 ), wxDefaultSize );

    m_alive = std::make_shared<std::atomic<bool>>( true );
    m_requestToken = 0;
    m_queryInProgress = false;

    m_mainPanel = new REV_SYNTHWAVE_PANEL( this );

    wxBoxSizer* dialogSizer = new wxBoxSizer( wxVERTICAL );
    dialogSizer->Add( m_mainPanel, 1, wxEXPAND );
    SetSizer( dialogSizer );

    wxBoxSizer* mainSizer = new wxBoxSizer( wxVERTICAL );

    // Title - using REV_SYNTH_LABEL for true transparency on Windows
    REV_SYNTH_LABEL* titleLabel = new REV_SYNTH_LABEL( m_mainPanel, wxID_ANY, wxT( "DESIGN REVIEW" ) );
    wxFont titleFont = titleLabel->GetFont();
    titleFont.SetPointSize( 18 );
    titleFont.SetWeight( wxFONTWEIGHT_BOLD );
    titleLabel->SetFont( titleFont );
    titleLabel->SetForegroundColour( REV_ORANGE );
    mainSizer->Add( titleLabel, 0, wxALL | wxALIGN_CENTER_HORIZONTAL, 10 );

    REV_SYNTH_LABEL* subtitle = new REV_SYNTH_LABEL( m_mainPanel, wxID_ANY, wxT( "[ AI-POWERED DESIGN VERIFICATION CHECKLIST ]" ) );
    subtitle->SetForegroundColour( REV_CYAN );
    mainSizer->Add( subtitle, 0, wxBOTTOM | wxALIGN_CENTER_HORIZONTAL, 10 );

    // Shared provider + context panels
    m_aiProviderPanel = new PANEL_AI_PROVIDER( m_mainPanel, AI_COLORS::NEON_PURPLE );
    mainSizer->Add( m_aiProviderPanel, 0, wxALIGN_CENTER_HORIZONTAL | wxBOTTOM, 8 );

    m_aiContextPanel = new PANEL_AI_CONTEXT( m_mainPanel, AI_CONTEXT::SCOPE::HIERARCHY );
    mainSizer->Add( m_aiContextPanel, 0, wxALIGN_CENTER_HORIZONTAL | wxBOTTOM, 10 );

    // Circuit type selector
    wxBoxSizer* typeSizer = new wxBoxSizer( wxHORIZONTAL );
    REV_SYNTH_LABEL* typeLabel = new REV_SYNTH_LABEL( m_mainPanel, wxID_ANY, wxT( "Circuit Type:" ) );
    typeLabel->SetForegroundColour( REV_YELLOW );
    typeSizer->Add( typeLabel, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 10 );

    m_circuitType = new wxChoice( m_mainPanel, wxID_ANY );
    m_circuitType->Append( wxT( "Auto-Detect" ) );
    m_circuitType->Append( wxT( "Power Supply" ) );
    m_circuitType->Append( wxT( "Digital Logic" ) );
    m_circuitType->Append( wxT( "Analog/Mixed Signal" ) );
    m_circuitType->Append( wxT( "Microcontroller" ) );
    m_circuitType->Append( wxT( "Motor Driver" ) );
    m_circuitType->Append( wxT( "Audio" ) );
    m_circuitType->Append( wxT( "RF/Wireless" ) );
    m_circuitType->Append( wxT( "Sensor Interface" ) );
    m_circuitType->SetSelection( 0 );
    typeSizer->Add( m_circuitType, 1, wxEXPAND );
    mainSizer->Add( typeSizer, 0, wxEXPAND | wxLEFT | wxRIGHT, 15 );

    // Generate button
    m_generateBtn = new REV_NEON_BUTTON( m_mainPanel, wxID_ANY, wxT( ">> GENERATE CHECKLIST <<" ), REV_ORANGE );
    m_generateBtn->SetMinSize( wxSize( 250, 45 ) );
    mainSizer->Add( m_generateBtn, 0, wxALIGN_CENTER_HORIZONTAL | wxTOP | wxBOTTOM, 10 );

    // Progress
    m_progressGauge = new wxGauge( m_mainPanel, wxID_ANY, 100, wxDefaultPosition, wxSize( -1, 8 ) );
    mainSizer->Add( m_progressGauge, 0, wxEXPAND | wxLEFT | wxRIGHT, 15 );
    // Improved UI components
    m_statusIndicator = new AI_STATUS_INDICATOR( m_mainPanel );
    m_statusIndicator->SetStatus( AI_STATUS_INDICATOR::READY );
    mainSizer->Add( m_statusIndicator, 0, wxALIGN_CENTER_HORIZONTAL | wxTOP, 8 );

    m_progressBarNew = new AI_PROGRESS_BAR( m_mainPanel, AI_COLORS::NEON_PURPLE );
    m_progressBarNew->SetProgress( 0 );
    mainSizer->Add( m_progressBarNew, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 15 );

    m_statusLabel = new REV_SYNTH_LABEL( m_mainPanel, wxID_ANY, wxT( "Ready" ) );
    m_statusLabel->SetForegroundColour( wxColour( 0, 255, 180 ) );
    mainSizer->Add( m_statusLabel, 0, wxLEFT | wxTOP, 15 );

    // Score display
    m_scoreLabel = new REV_SYNTH_LABEL( m_mainPanel, wxID_ANY, wxT( "Review Score: --" ) );
    m_scoreLabel->SetForegroundColour( REV_GREEN );
    wxFont scoreFont = m_scoreLabel->GetFont();
    scoreFont.SetPointSize( 14 );
    scoreFont.SetWeight( wxFONTWEIGHT_BOLD );
    m_scoreLabel->SetFont( scoreFont );
    mainSizer->Add( m_scoreLabel, 0, wxALL | wxALIGN_CENTER_HORIZONTAL, 5 );

    // Checklist tree
    REV_SYNTH_LABEL* checkLabel = new REV_SYNTH_LABEL( m_mainPanel, wxID_ANY, wxT( "> DESIGN CHECKLIST:" ) );
    checkLabel->SetForegroundColour( REV_YELLOW );
    mainSizer->Add( checkLabel, 0, wxLEFT | wxTOP, 15 );

    m_checklistTree = new wxTreeCtrl( m_mainPanel, wxID_ANY, wxDefaultPosition, wxSize( -1, 200 ),
                                      wxTR_DEFAULT_STYLE | wxTR_HAS_BUTTONS | wxBORDER_SIMPLE );
    m_checklistTree->SetBackgroundColour( wxColour( 15, 5, 30 ) );
    m_checklistTree->SetForegroundColour( REV_CYAN );
    mainSizer->Add( m_checklistTree, 1, wxEXPAND | wxLEFT | wxRIGHT, 15 );

    // Issues output
    REV_SYNTH_LABEL* issueLabel = new REV_SYNTH_LABEL( m_mainPanel, wxID_ANY, wxT( "> IDENTIFIED ISSUES & RECOMMENDATIONS:" ) );
    issueLabel->SetForegroundColour( REV_YELLOW );
    mainSizer->Add( issueLabel, 0, wxLEFT | wxTOP, 15 );

    m_issuesOutput = new wxTextCtrl( m_mainPanel, wxID_ANY, wxEmptyString, wxDefaultPosition,
                                     wxSize( -1, 150 ), wxTE_MULTILINE | wxTE_READONLY | wxBORDER_SIMPLE );
    m_issuesOutput->SetBackgroundColour( wxColour( 10, 3, 20 ) );
    m_issuesOutput->SetForegroundColour( wxColour( 0, 255, 180 ) );
    wxFont monoFont( 9, wxFONTFAMILY_TELETYPE, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_NORMAL );
    m_issuesOutput->SetFont( monoFont );
    mainSizer->Add( m_issuesOutput, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 15 );

    // Bottom buttons
    wxBoxSizer* btnSizer = new wxBoxSizer( wxHORIZONTAL );
    m_exportBtn = new REV_NEON_BUTTON( m_mainPanel, wxID_ANY, wxT( "EXPORT REPORT" ), REV_CYAN );
    m_closeBtn = new REV_NEON_BUTTON( m_mainPanel, wxID_CLOSE, wxT( "CLOSE" ), REV_PINK );
    btnSizer->Add( m_exportBtn, 0, wxALL, 5 );
    btnSizer->AddStretchSpacer();
    btnSizer->Add( m_closeBtn, 0, wxALL, 5 );
    mainSizer->Add( btnSizer, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 15 );

    m_mainPanel->SetSizer( mainSizer );
    Layout();
    Centre( wxBOTH );

    // Animation timer
    m_animTimer = new wxTimer( this );
    Bind( wxEVT_TIMER, &DIALOG_DESIGN_REVIEW::OnAnimTimer, this );
    m_animTimer->Start( 50 );

    // Event bindings
    Bind( wxEVT_BUTTON, &DIALOG_DESIGN_REVIEW::OnGenerateClick, this, m_generateBtn->GetId() );
    Bind( wxEVT_BUTTON, &DIALOG_DESIGN_REVIEW::OnExportClick, this, m_exportBtn->GetId() );
    Bind( wxEVT_BUTTON, &DIALOG_DESIGN_REVIEW::OnCloseClick, this, m_closeBtn->GetId() );
}

DIALOG_DESIGN_REVIEW::~DIALOG_DESIGN_REVIEW()
{
    if( m_alive )
        m_alive->store( false );
    m_requestToken++;
    m_queryInProgress = false;

    if( m_animTimer )
    {
        m_animTimer->Stop();
        delete m_animTimer;
    }
}

void DIALOG_DESIGN_REVIEW::OnAnimTimer( wxTimerEvent& aEvent )
{
    m_animPhase += 0.05f;
    if( m_animPhase > 6.28318f )
        m_animPhase -= 6.28318f;

    REV_SYNTHWAVE_PANEL* panel = dynamic_cast<REV_SYNTHWAVE_PANEL*>( m_mainPanel );
    if( panel )
        panel->SetAnimationPhase( m_animPhase );

    float pulse = 0.5f + 0.3f * sin( m_animPhase * 2.0f );
    REV_NEON_BUTTON* generateBtn = dynamic_cast<REV_NEON_BUTTON*>( m_generateBtn );
    if( generateBtn )
        generateBtn->SetGlowIntensity( pulse );
    // Animate improved UI components
    m_statusIndicator->SetAnimationPhase( m_animPhase );
    m_progressBarNew->SetAnimationPhase( m_animPhase );
}

void DIALOG_DESIGN_REVIEW::OnChecklistItemToggle( wxTreeEvent& aEvent )
{
    // Toggle check state would go here
    aEvent.Skip();
}

wxString DIALOG_DESIGN_REVIEW::ExtractSchematicContext()
{
    wxString context;

    if( !m_parent )
        return context;

    AI_CONTEXT::SCOPE scope = m_aiContextPanel ? m_aiContextPanel->GetScope()
                                              : AI_CONTEXT::SCOPE::HIERARCHY;

    struct SYM_ENTRY
    {
        SCH_SYMBOL*    symbol;
        SCH_SHEET_PATH sheet;
    };

    std::vector<SYM_ENTRY> symbols;

    auto addSymbol = [&]( SCH_SYMBOL* symbol, const SCH_SHEET_PATH& sheet )
    {
        if( symbol )
            symbols.push_back( { symbol, sheet } );
    };

    if( scope == AI_CONTEXT::SCOPE::SELECTION )
    {
        SCH_SHEET_PATH sheet = m_parent->GetCurrentSheet();
        SELECTION& selection = m_parent->GetCurrentSelection();

        for( EDA_ITEM* item : selection )
        {
            if( SCH_SYMBOL* symbol = dynamic_cast<SCH_SYMBOL*>( item ) )
                addSymbol( symbol, sheet );
        }
    }
    else if( scope == AI_CONTEXT::SCOPE::CURRENT_SHEET )
    {
        SCH_SCREEN* screen = m_parent->GetScreen();
        if( screen )
        {
            SCH_SHEET_PATH sheet = m_parent->GetCurrentSheet();
            for( SCH_ITEM* item : screen->Items().OfType( SCH_SYMBOL_T ) )
                addSymbol( static_cast<SCH_SYMBOL*>( item ), sheet );
        }
    }
    else
    {
        SCHEMATIC& schematic = m_parent->Schematic();
        SCH_SHEET_LIST sheetList = schematic.Hierarchy();

        for( SCH_SHEET_PATH& sheet : sheetList )
        {
            SCH_SCREEN* sheetScreen = sheet.LastScreen();
            if( !sheetScreen )
                continue;

            for( SCH_ITEM* item : sheetScreen->Items().OfType( SCH_SYMBOL_T ) )
                addSymbol( static_cast<SCH_SYMBOL*>( item ), sheet );
        }
    }

    context += wxT( "SCHEMATIC DESIGN REVIEW DATA\n" );
    context += wxT( "============================\n\n" );

    // Component summary
    std::map<wxString, int> componentTypes;
    int totalComponents = 0;

    for( const SYM_ENTRY& entry : symbols )
    {
        if( entry.symbol->GetLibId().GetLibNickname().wx_str().Contains( wxT( "power" ) ) )
            continue;

        wxString ref = entry.symbol->GetRef( &entry.sheet );
        wxString prefix = ref.Left( 1 );
        componentTypes[prefix]++;
        totalComponents++;
    }

    context += wxT( "COMPONENT SUMMARY:\n" );
    for( auto& pair : componentTypes )
    {
        wxString typeName;
        if( pair.first == wxT( "R" ) ) typeName = wxT( "Resistors" );
        else if( pair.first == wxT( "C" ) ) typeName = wxT( "Capacitors" );
        else if( pair.first == wxT( "L" ) ) typeName = wxT( "Inductors" );
        else if( pair.first == wxT( "D" ) ) typeName = wxT( "Diodes" );
        else if( pair.first == wxT( "Q" ) ) typeName = wxT( "Transistors" );
        else if( pair.first == wxT( "U" ) ) typeName = wxT( "ICs" );
        else if( pair.first == wxT( "J" ) ) typeName = wxT( "Connectors" );
        else if( pair.first == wxT( "SW" ) ) typeName = wxT( "Switches" );
        else typeName = pair.first;

        context += wxString::Format( wxT( "- %s: %d\n" ), typeName, pair.second );
    }
    context += wxString::Format( wxT( "Total: %d components\n\n" ), totalComponents );

    // Detailed component list
    context += wxT( "COMPONENT DETAILS:\n" );
    for( const SYM_ENTRY& entry : symbols )
    {
        if( entry.symbol->GetLibId().GetLibNickname().wx_str().Contains( wxT( "power" ) ) )
            continue;

        wxString ref = entry.symbol->GetRef( &entry.sheet );
        wxString value = entry.symbol->GetValue( true, &entry.sheet, false );
        wxString lib = entry.symbol->GetLibId().GetLibItemName().wx_str();

        context += wxString::Format( wxT( "- %s: %s (%s)\n" ), ref, value, lib );
    }

    // Power rails
    context += wxT( "\nPOWER RAILS:\n" );
    std::set<wxString> powerRails;
    for( const SYM_ENTRY& entry : symbols )
    {
        if( entry.symbol->GetLibId().GetLibNickname().wx_str().Contains( wxT( "power" ) ) )
            powerRails.insert( entry.symbol->GetValue( true, &entry.sheet, false ) );
    }
    for( const wxString& rail : powerRails )
    {
        context += wxString::Format( wxT( "- %s\n" ), rail );
    }

    return context;
}

wxString DIALOG_DESIGN_REVIEW::CaptureSchematicImage()
{
    SCH_SCREEN* screen = m_parent->GetScreen();
    if( !screen )
        return wxEmptyString;

    wxRect drawArea;
    VECTOR2I pageSize = m_parent->GetPageSizeIU();
    drawArea.SetSize( wxSize( pageSize.x, pageSize.y ) );

    double ppi = 150;
    double inch2Iu = 1000.0 * schIUScale.IU_PER_MILS;
    double scale = ppi / inch2Iu;
    wxSize dcsize = drawArea.GetSize();

    int maxdim = std::max( dcsize.x, dcsize.y );
    const int maxbitmapsize = 2000;
    while( int( maxdim * scale ) > maxbitmapsize )
    {
        ppi = ppi / 1.5;
        scale = ppi / inch2Iu;
    }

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

wxString DIALOG_DESIGN_REVIEW::GenerateChecklist()
{
    AI_PROVIDER_MANAGER& manager = AI_PROVIDER_MANAGER::Instance();
    auto provider = manager.GetCurrentProvider();

    if( !provider || !provider->IsConfigured() )
    {
        return wxT( "ERROR: No AI provider configured.\n\n" )
               wxT( "Please configure an AI provider in the AI Assistant dialog first.\n" )
               wxT( "Go to Tools > AI Assistant and click CONFIG to set up your API key." );
    }

    wxString context = ExtractSchematicContext();
    wxString circuitType = m_circuitType->GetStringSelection();

    wxString prompt = AI_CONTEXT::EngineeringPreamble() + wxT( "You are an expert electronics design engineer performing a design review. " )
                      wxT( "Analyze this schematic and generate a comprehensive design review checklist.\n\n" );

    prompt += context;

    if( circuitType != wxT( "Auto-Detect" ) )
    {
        prompt += wxString::Format( wxT( "\nCircuit Type: %s\n" ), circuitType );
    }

    prompt += wxT( "\n\nReturn your response as JSON only (no Markdown, no code fences). " )
              wxT( "Use this schema:\n\n" )
              wxT( "{\n" )
              wxT( "  \"circuit_identification\": {\n" )
              wxT( "    \"type\": \"...\",\n" )
              wxT( "    \"function\": \"...\"\n" )
              wxT( "  },\n" )
              wxT( "  \"review_score\": 0,\n" )
              wxT( "  \"checklist\": [\n" )
              wxT( "    {\n" )
              wxT( "      \"category\": \"POWER SUPPLY\",\n" )
              wxT( "      \"items\": [\n" )
              wxT( "        { \"status\": \"review\", \"text\": \"Decoupling capacitors present\", \"reason\": \"...\" }\n" )
              wxT( "      ]\n" )
              wxT( "    }\n" )
              wxT( "  ],\n" )
              wxT( "  \"issues_found\": [\"...\"],\n" )
              wxT( "  \"recommendations\": [\"...\"],\n" )
              wxT( "  \"notes\": \"...\"\n" )
              wxT( "}\n\n" )
              wxT( "Rules:\n" )
              wxT( "- status must be one of: pass, fail, review.\n" )
              wxT( "- Keep checklist item text short and actionable.\n" )
              wxT( "- If uncertain, use status=review and explain in reason.\n" )
              wxT( "- If no issues, return an empty issues_found array.\n" );

    wxString imageBase64 = CaptureSchematicImage();

    AI_RESPONSE response;
    if( !imageBase64.IsEmpty() && provider->SupportsVision() )
        response = provider->QueryWithImage( prompt, imageBase64, wxT( "image/png" ) );
    else
        response = provider->Query( prompt );

    if( response.success )
        return response.text;
    else
        return wxString::Format( wxT( "Error from %s:\n%s" ), provider->GetName(), response.error );
}

bool DIALOG_DESIGN_REVIEW::PopulateChecklist( const wxString& aAIResponse )
{
    m_checklistTree->DeleteAllItems();

    wxTreeItemId root = m_checklistTree->AddRoot( wxT( "Design Review Checklist" ) );

    wxString trimmed = aAIResponse;
    trimmed.Trim( true ).Trim( false );
    if( trimmed.StartsWith( wxT( "Error" ) ) || trimmed.StartsWith( wxT( "ERROR" ) ) )
    {
        wxTreeItemId node = m_checklistTree->AppendItem(
                root, wxT( "[!] Provider error (see analysis output)" ) );
        m_checklistTree->SetItemTextColour( node, REV_PINK );
        m_checklistTree->ExpandAll();

        m_issuesOutput->SetValue( trimmed );
        m_scoreLabel->SetLabel( wxT( "Review Score: (failed)" ) );
        return false;
    }

    json parsed;
    wxString parseError;

    if( !extractFirstJsonObject( aAIResponse, parsed, parseError ) )
    {
        wxTreeItemId node = m_checklistTree->AppendItem(
                root, wxT( "[?] Could not parse JSON response (see analysis output)" ) );
        m_checklistTree->SetItemTextColour( node, REV_ORANGE );
        m_checklistTree->ExpandAll();

        wxString out;
        out += wxT( "ERROR: Provider did not return valid JSON.\n" );
        out += parseError + wxT( "\n\n" );
        out += wxT( "RAW RESPONSE:\n" );
        out += wxT( "-------------\n" );
        out += aAIResponse;

        m_issuesOutput->SetValue( out );
        m_scoreLabel->SetLabel( wxT( "Review Score: (unparsed)" ) );
        return false;
    }

    // Score
    int score = -1;
    if( parsed.contains( "review_score" ) )
    {
        if( parsed["review_score"].is_number_integer() )
            score = parsed["review_score"].get<int>();
        else if( parsed["review_score"].is_number_float() )
            score = static_cast<int>( parsed["review_score"].get<double>() );
    }

    if( score >= 0 )
        m_scoreLabel->SetLabel( wxString::Format( wxT( "Review Score: %d/100" ), score ) );
    else
        m_scoreLabel->SetLabel( wxT( "Review Score: (not provided)" ) );

    // Checklist tree
    if( parsed.contains( "checklist" ) && parsed["checklist"].is_array() )
    {
        for( const json& cat : parsed["checklist"] )
        {
            if( !cat.is_object() )
                continue;

            wxString category = wxT( "CATEGORY" );
            if( cat.contains( "category" ) && cat["category"].is_string() )
                category = wxString::FromUTF8( cat["category"].get<std::string>().c_str() );

            wxTreeItemId catNode = m_checklistTree->AppendItem( root, category );
            m_checklistTree->SetItemTextColour( catNode, REV_YELLOW );

            if( !cat.contains( "items" ) || !cat["items"].is_array() )
                continue;

            for( const json& item : cat["items"] )
            {
                if( !item.is_object() )
                    continue;

                wxString status;
                if( item.contains( "status" ) && item["status"].is_string() )
                    status = wxString::FromUTF8( item["status"].get<std::string>().c_str() );

                wxString text;
                if( item.contains( "text" ) && item["text"].is_string() )
                    text = wxString::FromUTF8( item["text"].get<std::string>().c_str() );

                wxString reason;
                if( item.contains( "reason" ) && item["reason"].is_string() )
                    reason = wxString::FromUTF8( item["reason"].get<std::string>().c_str() );

                status.MakeLower();

                wxString prefix = wxT( "[?]" );
                wxColour color = REV_CYAN;

                if( status == wxT( "pass" ) )
                {
                    prefix = wxT( "[x]" );
                    color = REV_GREEN;
                }
                else if( status == wxT( "fail" ) )
                {
                    prefix = wxT( "[ ]" );
                    color = REV_ORANGE;
                }

                wxString line = prefix + wxT( " " ) + text;
                reason.Trim( true ).Trim( false );
                if( !reason.IsEmpty() )
                {
                    if( reason.Length() > 120 )
                        reason = reason.Left( 120 ) + wxT( "..." );
                    line += wxT( "  —  " ) + reason;
                }

                wxTreeItemId itemNode = m_checklistTree->AppendItem( catNode, line );
                m_checklistTree->SetItemTextColour( itemNode, color );
            }
        }
    }
    else
    {
        wxTreeItemId node = m_checklistTree->AppendItem( root, wxT( "(No checklist provided)" ) );
        m_checklistTree->SetItemTextColour( node, REV_ORANGE );
    }

    m_checklistTree->ExpandAll();

    // Issues / recommendations output
    wxString output;

    if( parsed.contains( "circuit_identification" ) && parsed["circuit_identification"].is_object() )
    {
        const json& ci = parsed["circuit_identification"];
        wxString type;
        wxString function;

        if( ci.contains( "type" ) && ci["type"].is_string() )
            type = wxString::FromUTF8( ci["type"].get<std::string>().c_str() );

        if( ci.contains( "function" ) && ci["function"].is_string() )
            function = wxString::FromUTF8( ci["function"].get<std::string>().c_str() );

        if( !type.IsEmpty() || !function.IsEmpty() )
        {
            output += wxT( "CIRCUIT IDENTIFICATION:\n" );
            if( !type.IsEmpty() )
                output += wxString::Format( wxT( "- Type: %s\n" ), type );
            if( !function.IsEmpty() )
                output += wxString::Format( wxT( "- Function: %s\n" ), function );
            output += wxT( "\n" );
        }
    }

    if( parsed.contains( "issues_found" ) && parsed["issues_found"].is_array() )
    {
        output += wxT( "ISSUES FOUND:\n" );
        int count = 0;
        for( const json& i : parsed["issues_found"] )
        {
            if( i.is_string() )
            {
                output += wxString::Format( wxT( "- %s\n" ), wxString::FromUTF8( i.get<std::string>().c_str() ) );
                count++;
            }
        }
        if( count == 0 )
            output += wxT( "(none)\n" );
        output += wxT( "\n" );
    }

    if( parsed.contains( "recommendations" ) && parsed["recommendations"].is_array() )
    {
        output += wxT( "RECOMMENDATIONS:\n" );
        int count = 0;
        for( const json& r : parsed["recommendations"] )
        {
            if( r.is_string() )
            {
                output += wxString::Format( wxT( "- %s\n" ), wxString::FromUTF8( r.get<std::string>().c_str() ) );
                count++;
            }
        }
        if( count == 0 )
            output += wxT( "(none)\n" );
        output += wxT( "\n" );
    }

    if( parsed.contains( "notes" ) && parsed["notes"].is_string() )
    {
        wxString notes = wxString::FromUTF8( parsed["notes"].get<std::string>().c_str() );
        if( !notes.IsEmpty() )
        {
            output += wxT( "NOTES:\n" );
            output += notes + wxT( "\n" );
        }
    }

    if( output.IsEmpty() )
        output = wxT( "(No additional details provided.)" );

    m_issuesOutput->SetValue( output );
    return true;
}

void DIALOG_DESIGN_REVIEW::OnGenerateClick( wxCommandEvent& aEvent )
{
    REV_NEON_BUTTON* generateBtn = dynamic_cast<REV_NEON_BUTTON*>( m_generateBtn );
    REV_NEON_BUTTON* exportBtn = dynamic_cast<REV_NEON_BUTTON*>( m_exportBtn );

    if( m_queryInProgress )
    {
        // Soft-cancel: we cannot abort the HTTP call, but we ignore its result.
        m_requestToken++;
        m_queryInProgress = false;

        if( generateBtn )
        {
            generateBtn->SetLabel( wxT( ">> GENERATE CHECKLIST <<" ) );
            generateBtn->SetEnabled( true );
        }

        if( exportBtn )
            exportBtn->SetEnabled( !m_issuesOutput->GetValue().IsEmpty() );

        m_statusLabel->SetLabel( wxT( ">> CANCELED" ) );
        m_statusIndicator->SetStatus( AI_STATUS_INDICATOR::WARNING, wxT( "CANCELED" ) );
        m_progressBarNew->SetIndeterminate( false );
        m_progressBarNew->SetProgress( 0 );
        if( m_aiProviderPanel )
            m_aiProviderPanel->SetControlsEnabled( true );
        if( m_aiContextPanel )
            m_aiContextPanel->SetControlsEnabled( true );
        if( m_circuitType )
            m_circuitType->Enable( true );

        m_progressGauge->SetValue( 0 );
        return;
    }

    AI_PROVIDER_MANAGER& mgr = AI_PROVIDER_MANAGER::Instance();
    auto provider = mgr.GetCurrentProvider();

    if( !provider )
    {
        m_statusIndicator->SetStatus( AI_STATUS_INDICATOR::ERROR_STATUS, wxT( "NO PROVIDER" ) );
        m_issuesOutput->SetValue( wxT( "Error: No AI provider configured.\n\nPlease configure an AI provider in Tools > AI Assistant." ) );
        return;
    }

    if( !provider->IsConfigured() )
    {
        m_statusIndicator->SetStatus( AI_STATUS_INDICATOR::ERROR_STATUS, wxT( "NOT CONFIGURED" ) );
        m_issuesOutput->SetValue( wxString::Format( wxT( "Error: %s is not configured.\n\nPlease set your API key in Tools > AI Assistant > CONFIG." ),
                                                    provider->GetName() ) );
        return;
    }

    if( m_aiProviderPanel )
        m_aiProviderPanel->SetControlsEnabled( false );
    if( m_aiContextPanel )
        m_aiContextPanel->SetControlsEnabled( false );
    if( m_circuitType )
        m_circuitType->Enable( false );

    if( exportBtn )
        exportBtn->SetEnabled( false );

    m_issuesOutput->SetValue( wxT( ">> ANALYZING SCHEMATIC DESIGN...\n" ) );
    m_progressGauge->SetValue( 20 );
    m_statusLabel->SetLabel( wxT( "Extracting schematic data..." ) );
    m_statusIndicator->SetStatus( AI_STATUS_INDICATOR::WORKING, wxT( "REVIEWING" ) );
    m_progressBarNew->SetIndeterminate( true );

    if( generateBtn )
    {
        generateBtn->SetLabel( wxT( "CANCEL" ) );
        generateBtn->SetEnabled( true );
    }

    m_queryInProgress = true;
    std::uint64_t token = ++m_requestToken;
    std::shared_ptr<std::atomic<bool>> alive = m_alive;

    wxYield();

    if( token != m_requestToken.load() )
        return; // canceled/superseded before starting

    wxString context = ExtractSchematicContext();
    wxString circuitType = m_circuitType->GetStringSelection();

    // Build prompt (main thread)
    wxString prompt = AI_CONTEXT::EngineeringPreamble() + wxT( "You are an expert electronics design engineer performing a design review. " )
                      wxT( "Analyze this schematic and generate a comprehensive design review checklist.\n\n" );

    prompt += context;

    if( circuitType != wxT( "Auto-Detect" ) )
        prompt += wxString::Format( wxT( "\nCircuit Type: %s\n" ), circuitType );

    prompt += wxT( "\n\nReturn your response as JSON only (no Markdown, no code fences). " )
              wxT( "Use this schema:\n\n" )
              wxT( "{\n" )
              wxT( "  \"circuit_identification\": {\n" )
              wxT( "    \"type\": \"...\",\n" )
              wxT( "    \"function\": \"...\"\n" )
              wxT( "  },\n" )
              wxT( "  \"review_score\": 0,\n" )
              wxT( "  \"checklist\": [\n" )
              wxT( "    {\n" )
              wxT( "      \"category\": \"POWER SUPPLY\",\n" )
              wxT( "      \"items\": [\n" )
              wxT( "        { \"status\": \"review\", \"text\": \"Decoupling capacitors present\", \"reason\": \"...\" }\n" )
              wxT( "      ]\n" )
              wxT( "    }\n" )
              wxT( "  ],\n" )
              wxT( "  \"issues_found\": [\"...\"],\n" )
              wxT( "  \"recommendations\": [\"...\"],\n" )
              wxT( "  \"notes\": \"...\"\n" )
              wxT( "}\n\n" )
              wxT( "Rules:\n" )
              wxT( "- status must be one of: pass, fail, review.\n" )
              wxT( "- Keep checklist item text short and actionable.\n" )
              wxT( "- If uncertain, use status=review and explain in reason.\n" )
              wxT( "- If no issues, return an empty issues_found array.\n" );

    wxString imageBase64;
    if( provider->SupportsVision() )
        imageBase64 = CaptureSchematicImage();

    m_progressGauge->SetValue( 40 );
    m_statusLabel->SetLabel( wxT( "Generating design review checklist..." ) );

    wxYield();

    if( token != m_requestToken.load() )
        return; // canceled/superseded before starting request

    std::thread( [this, alive, token, provider, prompt, imageBase64]()
    {
        AI_RESPONSE response;
        if( !imageBase64.IsEmpty() && provider->SupportsVision() )
            response = provider->QueryWithImage( prompt, imageBase64, wxT( "image/png" ) );
        else
            response = provider->Query( prompt );

        wxString result = response.success ? response.text
                                          : wxString::Format( wxT( "Error from %s:\n%s" ),
                                                              provider->GetName(), response.error );

        wxTheApp->CallAfter( [this, alive, token, result]()
        {
            if( !alive || !alive->load() )
                return;

            if( token != m_requestToken.load() )
                return; // canceled/superseded

            m_queryInProgress = false;

            REV_NEON_BUTTON* generateBtn2 = dynamic_cast<REV_NEON_BUTTON*>( m_generateBtn );
            REV_NEON_BUTTON* exportBtn2 = dynamic_cast<REV_NEON_BUTTON*>( m_exportBtn );

            if( generateBtn2 )
            {
                generateBtn2->SetLabel( wxT( ">> GENERATE CHECKLIST <<" ) );
                generateBtn2->SetEnabled( true );
            }

            if( m_aiProviderPanel )
                m_aiProviderPanel->SetControlsEnabled( true );
            if( m_aiContextPanel )
                m_aiContextPanel->SetControlsEnabled( true );
            if( m_circuitType )
                m_circuitType->Enable( true );

            m_progressGauge->SetValue( 80 );
            m_statusLabel->SetLabel( wxT( "Parsing results..." ) );

            bool parsedOk = PopulateChecklist( result );

            m_progressGauge->SetValue( 100 );

            if( parsedOk )
            {
                if( exportBtn2 )
                    exportBtn2->SetEnabled( true );

                m_statusLabel->SetLabel( wxT( "Review complete" ) );
                m_statusIndicator->SetStatus( AI_STATUS_INDICATOR::SUCCESS, wxT( "COMPLETE" ) );
                m_progressBarNew->SetIndeterminate( false );
                m_progressBarNew->SetProgress( 100 );
            }
            else
            {
                if( exportBtn2 )
                    exportBtn2->SetEnabled( false );

                m_statusLabel->SetLabel( wxT( "Review failed" ) );
                m_statusIndicator->SetStatus( AI_STATUS_INDICATOR::ERROR_STATUS, wxT( "FAILED" ) );
                m_progressBarNew->SetIndeterminate( false );
                m_progressBarNew->SetProgress( 0 );
            }
        } );
    } ).detach();
}

void DIALOG_DESIGN_REVIEW::OnExportClick( wxCommandEvent& aEvent )
{
    wxString content = m_issuesOutput->GetValue();
    if( content.IsEmpty() )
    {
        wxMessageBox( wxT( "No review to export. Generate checklist first." ),
                      wxT( "Export" ), wxOK | wxICON_INFORMATION, this );
        return;
    }

    wxFileDialog dlg( this, wxT( "Export Design Review" ), wxEmptyString, wxT( "design_review.md" ),
                      wxT( "Markdown files (*.md)|*.md|Text files (*.txt)|*.txt|All files (*.*)|*.*" ),
                      wxFD_SAVE | wxFD_OVERWRITE_PROMPT );

    if( dlg.ShowModal() == wxID_OK )
    {
        wxString filename = dlg.GetPath();
        wxFFileOutputStream output( filename );
        if( output.IsOk() )
        {
            wxString header = wxT( "# Design Review Report\n\n" );
            header += wxT( "Generated by KiCad AI Design Review\n\n" );
            header += wxT( "---\n\n" );

            wxString fullContent = header + content;
            output.Write( fullContent.utf8_str(), fullContent.Len() );
            m_statusLabel->SetLabel( wxT( "Exported to: " ) + filename );
        }
    }
}

void DIALOG_DESIGN_REVIEW::OnCloseClick( wxCommandEvent& aEvent )
{
    EndModal( wxID_CLOSE );
}
