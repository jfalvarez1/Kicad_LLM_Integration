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

#include <dialogs/dialog_power_analysis.h>
#include <dialogs/panel_ai_provider.h>
#include <dialogs/ai_ui_components.h>
#include <dialogs/panel_ai_context.h>
#include <sch_edit_frame.h>
#include <printing/sch_printout.h>
#include <schematic.h>
#include <sch_screen.h>
#include <sch_symbol.h>
#include <sch_sheet.h>
#include <sch_sheet_path.h>
#include <sch_label.h>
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
#include <wx/display.h>
#include <algorithm>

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
#include <thread>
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
static const wxColour PWR_DARK( 15, 5, 30 );
static const wxColour PWR_PURPLE( 139, 0, 255 );
static const wxColour PWR_PINK( 255, 0, 128 );
static const wxColour PWR_CYAN( 0, 255, 255 );
static const wxColour PWR_YELLOW( 255, 255, 0 );
static const wxColour PWR_GREEN( 0, 255, 100 );
static const wxColour PWR_GRID( 40, 20, 60 );

// Custom panel with synthwave background


// Neon-styled button
class PWR_NEON_BUTTON : public wxPanel
{
public:
    PWR_NEON_BUTTON( wxWindow* parent, wxWindowID id, const wxString& label,
                     const wxColour& glowColor = PWR_GREEN )
        : wxPanel( parent, id ), m_label( label ), m_glowColor( glowColor ),
          m_hover( false ), m_glowIntensity( 0.5f ), m_enabled( true )
    {
        SetMinSize( wxSize( 120, 40 ) );
        SetBackgroundStyle( wxBG_STYLE_PAINT );
        Bind( wxEVT_PAINT, &PWR_NEON_BUTTON::OnPaint, this );
        Bind( wxEVT_ENTER_WINDOW, &PWR_NEON_BUTTON::OnMouseEnter, this );
        Bind( wxEVT_LEAVE_WINDOW, &PWR_NEON_BUTTON::OnMouseLeave, this );
        Bind( wxEVT_LEFT_DOWN, &PWR_NEON_BUTTON::OnClick, this );
    }

    void SetGlowIntensity( float intensity ) { m_glowIntensity = intensity; Refresh(); }
    void SetEnabled( bool enabled ) { m_enabled = enabled; Refresh(); }
    void SetLabel( const wxString& label ) override { m_label = label; Refresh(); }

private:
    void OnPaint( wxPaintEvent& evt )
    {
        wxPaintDC dc( this );
        wxSize size = GetSize();

        dc.SetBrush( wxBrush( wxColour( 20, 10, 40 ) ) );
        dc.SetPen( *wxTRANSPARENT_PEN );
        dc.DrawRectangle( 0, 0, size.GetWidth(), size.GetHeight() );

        int glowAlpha = m_enabled ? (int)(m_glowIntensity * (m_hover ? 255 : 180)) : 60;
        wxColour borderColor( m_glowColor.Red(), m_glowColor.Green(), m_glowColor.Blue(), glowAlpha );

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
class PWR_SYNTH_LABEL : public wxWindow
{
public:
    PWR_SYNTH_LABEL( wxWindow* parent, wxWindowID id, const wxString& label,
                     const wxPoint& pos = wxDefaultPosition, const wxSize& size = wxDefaultSize )
        // Opaque on purpose - see AI_TRANSPARENT_LABEL in ai_ui_components.h. This paints
        // its own BG_DARK surface, so wxTRANSPARENT_WINDOW ("do not erase my background")
        // contradicts it and made these headings drop out of about half of all paints.
        : wxWindow( parent, id, pos, size ),
          m_label( label ), m_foreground( *wxWHITE )
    {
        m_font = parent->GetFont();
        SetBackgroundStyle( wxBG_STYLE_PAINT );
        Bind( wxEVT_PAINT, &PWR_SYNTH_LABEL::OnPaint, this );
        Bind( wxEVT_ERASE_BACKGROUND, &PWR_SYNTH_LABEL::OnEraseBackground, this );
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
        wxClientDC dc( const_cast<PWR_SYNTH_LABEL*>( this ) );
        dc.SetFont( m_font );
        wxSize textSize = dc.GetTextExtent( m_label );
        return wxSize( textSize.GetWidth() + 4, textSize.GetHeight() + 4 );
    }

private:
    void OnPaint( wxPaintEvent& evt )
    {
        wxPaintDC dc( this );
        // Paint the surface rather than relying on the parent showing through:
        // a transparent window composites only if the parent repaints underneath
        // first, which made this label vanish in some dialogs and not others.
        dc.SetBackground( wxBrush( AI_COLORS::BG_DARK ) );
        dc.Clear();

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

DIALOG_POWER_ANALYSIS::DIALOG_POWER_ANALYSIS( SCH_EDIT_FRAME* aParent ) :
        DIALOG_SHIM( aParent, wxID_ANY, wxT( "AI POWER ANALYSIS" ), wxDefaultPosition,
                     wxSize( 900, 940 ), wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER ),
        m_parent( aParent ),
        m_animPhase( 0.0f )
{
    m_alive = std::make_shared<std::atomic<bool>>( true );
    m_requestToken = 0;
    m_queryInProgress = false;

    SetSizeHints( wxSize( 650, 500 ), wxDefaultSize );

    m_mainPanel = new AI_GLOW_PANEL( this, true, true );

    wxBoxSizer* dialogSizer = new wxBoxSizer( wxVERTICAL );
    dialogSizer->Add( m_mainPanel, 1, wxEXPAND );
    SetSizer( dialogSizer );

    wxBoxSizer* mainSizer = new wxBoxSizer( wxVERTICAL );

    // Reserve the decorative band AI_GLOW_PANEL paints across the top, so no
    // control is laid out over the sun or the grid.
    mainSizer->AddSpacer( AI_GLOW_PANEL::SceneBandHeight() );

    // Title - using PWR_SYNTH_LABEL for true transparency on Windows
    PWR_SYNTH_LABEL* titleLabel = new PWR_SYNTH_LABEL( m_mainPanel, wxID_ANY, wxT( "POWER ANALYSIS" ) );
    wxFont titleFont = titleLabel->GetFont();
    titleFont.SetPointSize( 18 );
    titleFont.SetWeight( wxFONTWEIGHT_BOLD );
    titleLabel->SetFont( titleFont );
    titleLabel->SetForegroundColour( PWR_GREEN );
    mainSizer->Add( titleLabel, 0, wxALL | wxALIGN_CENTER_HORIZONTAL, 10 );

    PWR_SYNTH_LABEL* subtitle = new PWR_SYNTH_LABEL( m_mainPanel, wxID_ANY, wxT( "[ AI-POWERED POWER DISTRIBUTION ANALYZER ]" ) );
    subtitle->SetForegroundColour( PWR_CYAN );
    mainSizer->Add( subtitle, 0, wxBOTTOM | wxALIGN_CENTER_HORIZONTAL, 10 );

    // Shared provider + context panels
    m_aiProviderPanel = new PANEL_AI_PROVIDER( m_mainPanel, AI_COLORS::NEON_CYAN );
    mainSizer->Add( m_aiProviderPanel, 0, wxALIGN_CENTER_HORIZONTAL | wxBOTTOM, 8 );

    m_aiContextPanel = new PANEL_AI_CONTEXT( m_mainPanel, AI_CONTEXT::SCOPE::HIERARCHY );
    mainSizer->Add( m_aiContextPanel, 0, wxALIGN_CENTER_HORIZONTAL | wxBOTTOM, 10 );

    // Power rails list
    PWR_SYNTH_LABEL* railLabel = new PWR_SYNTH_LABEL( m_mainPanel, wxID_ANY, wxT( "> DETECTED POWER RAILS:" ) );
    railLabel->SetForegroundColour( PWR_YELLOW );
    mainSizer->Add( railLabel, 0, wxLEFT | wxTOP, 15 );

    m_railList = new wxListCtrl( m_mainPanel, wxID_ANY, wxDefaultPosition, wxSize( -1, 150 ),
                                 wxLC_REPORT | wxLC_SINGLE_SEL | wxBORDER_SIMPLE );
    m_railList->SetBackgroundColour( wxColour( 15, 5, 30 ) );
    m_railList->SetForegroundColour( PWR_GREEN );
    // Every column here is read from the connection graph. There used to be "Est.
    // Current" and "Est. Power" columns, filled by apportioning an invented total across
    // rails by component count and dividing by a voltage guessed from the rail's NAME.
    // The result was numerology printed to three decimals, which reads as measurement.
    // Current cannot be derived from a schematic - it needs datasheets and an operating
    // point - so the columns are gone rather than blank.
    m_railList->InsertColumn( 0, wxT( "Rail" ), wxLIST_FORMAT_LEFT, 110 );
    m_railList->InsertColumn( 1, wxT( "Pins" ), wxLIST_FORMAT_CENTER, 60 );
    m_railList->InsertColumn( 2, wxT( "Driven by" ), wxLIST_FORMAT_LEFT, 180 );
    m_railList->InsertColumn( 3, wxT( "Loads" ), wxLIST_FORMAT_CENTER, 60 );
    m_railList->InsertColumn( 4, wxT( "Caps to GND" ), wxLIST_FORMAT_LEFT, 130 );
    m_railList->InsertColumn( 5, wxT( "Status" ), wxLIST_FORMAT_CENTER, 120 );
    mainSizer->Add( m_railList, 0, wxEXPAND | wxLEFT | wxRIGHT, 15 );

    // Component power list
    PWR_SYNTH_LABEL* compLabel = new PWR_SYNTH_LABEL( m_mainPanel, wxID_ANY, wxT( "> COMPONENTS ON THE BOARD:" ) );
    compLabel->SetForegroundColour( PWR_CYAN );
    mainSizer->Add( compLabel, 0, wxLEFT | wxTOP, 15 );

    m_componentList = new wxListCtrl( m_mainPanel, wxID_ANY, wxDefaultPosition, wxSize( -1, 120 ),
                                      wxLC_REPORT | wxLC_SINGLE_SEL | wxBORDER_SIMPLE );
    m_componentList->SetBackgroundColour( wxColour( 15, 5, 30 ) );
    m_componentList->SetForegroundColour( PWR_CYAN );
    m_componentList->InsertColumn( 0, wxT( "Reference" ), wxLIST_FORMAT_LEFT, 80 );
    m_componentList->InsertColumn( 1, wxT( "Value" ), wxLIST_FORMAT_LEFT, 100 );
    m_componentList->InsertColumn( 2, wxT( "Type" ), wxLIST_FORMAT_LEFT, 120 );
    // Same reasoning: the per-part current and power columns were a fixed table of
    // guesses by component type, not anything read from this schematic. An inventory of
    // what is on the board is useful; inventing its consumption is not.
    m_componentList->InsertColumn( 3, wxT( "Footprint" ), wxLIST_FORMAT_LEFT, 180 );
    mainSizer->Add( m_componentList, 0, wxEXPAND | wxLEFT | wxRIGHT, 15 );

    // Total power display (prominent) - assign to member variable
    // Was "TOTAL SYSTEM POWER: 0.000 W", filled by summing a table of per-component
    // guesses. A watt figure printed to three decimals is read as a measurement, and
    // this one was not derived from the design at all. What the schematic does support
    // is a statement of what the checks below can and cannot establish.
    m_totalPowerLabel = new PWR_SYNTH_LABEL( m_mainPanel, wxID_ANY,
                                             wxT( "Structural checks only - current needs "
                                                  "datasheets and an operating point" ) );
    wxFont powerFont = m_totalPowerLabel->GetFont();
    powerFont.SetPointSize( 14 );
    powerFont.SetWeight( wxFONTWEIGHT_BOLD );
    m_totalPowerLabel->SetFont( powerFont );
    m_totalPowerLabel->SetForegroundColour( PWR_YELLOW );
    mainSizer->Add( m_totalPowerLabel, 0, wxALL | wxALIGN_CENTER_HORIZONTAL, 10 );

    // Summary - assign to member variable
    m_summaryLabel = new PWR_SYNTH_LABEL( m_mainPanel, wxID_ANY, wxT( "Ready to analyze" ) );
    m_summaryLabel->SetForegroundColour( PWR_CYAN );
    wxFont sumFont = m_summaryLabel->GetFont();
    sumFont.SetWeight( wxFONTWEIGHT_BOLD );
    m_summaryLabel->SetFont( sumFont );
    mainSizer->Add( m_summaryLabel, 0, wxALL | wxALIGN_CENTER_HORIZONTAL, 10 );

    // Analyze button
    m_analyzeBtn = new PWR_NEON_BUTTON( m_mainPanel, wxID_ANY, wxT( ">> ANALYZE POWER <<" ), PWR_GREEN );
    m_analyzeBtn->SetMinSize( wxSize( 200, 45 ) );
    mainSizer->Add( m_analyzeBtn, 0, wxALIGN_CENTER_HORIZONTAL | wxTOP | wxBOTTOM, 10 );

    // Progress
    m_progressGauge = new wxGauge( m_mainPanel, wxID_ANY, 100, wxDefaultPosition, wxSize( -1, 8 ) );
    mainSizer->Add( m_progressGauge, 0, wxEXPAND | wxLEFT | wxRIGHT, 15 );

    // Created with "Ready" but later set to sentences like "Analysis complete (AI
    // commentary failed)". This label sizes itself from its text, and the sizer does not
    // re-run on a SetLabel, so the row keeps the width of the shortest string it ever
    // held and everything after it is clipped - it was showing "Analys". Give it room
    // for the longest message it can display.
    m_statusLabel = new PWR_SYNTH_LABEL( m_mainPanel, wxID_ANY, wxT( "Ready" ) );
    m_statusLabel->SetMinSize( wxSize( 420, -1 ) );
    m_statusLabel->SetForegroundColour( wxColour( 0, 255, 180 ) );
    mainSizer->Add( m_statusLabel, 0, wxLEFT | wxTOP, 15 );
    // Improved UI components
    m_statusIndicator = new AI_STATUS_INDICATOR( m_mainPanel );
    m_statusIndicator->SetStatus( AI_STATUS_INDICATOR::READY );
    mainSizer->Add( m_statusIndicator, 0, wxALIGN_CENTER_HORIZONTAL | wxTOP, 8 );

    m_progressBarNew = new AI_PROGRESS_BAR( m_mainPanel, AI_COLORS::NEON_CYAN );
    m_progressBarNew->SetProgress( 0 );
    mainSizer->Add( m_progressBarNew, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 15 );

    // Analysis output
    PWR_SYNTH_LABEL* analysisLabel = new PWR_SYNTH_LABEL( m_mainPanel, wxID_ANY, wxT( "> AI POWER ANALYSIS:" ) );
    analysisLabel->SetForegroundColour( PWR_YELLOW );
    mainSizer->Add( analysisLabel, 0, wxLEFT | wxTOP, 15 );

    m_analysisOutput = new wxTextCtrl( m_mainPanel, wxID_ANY, wxEmptyString, wxDefaultPosition,
                                       wxDefaultSize, wxTE_MULTILINE | wxTE_READONLY | wxBORDER_SIMPLE );
    m_analysisOutput->SetBackgroundColour( wxColour( 10, 3, 20 ) );
    m_analysisOutput->SetForegroundColour( wxColour( 0, 255, 180 ) );
    wxFont monoFont( 9, wxFONTFAMILY_TELETYPE, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_NORMAL );
    m_analysisOutput->SetFont( monoFont );

    // A floor, so this box cannot be the one that absorbs a height shortfall. It is the
    // only child with a stretch proportion, so without a minimum wxWidgets hands it
    // whatever is left over - which was nothing, and the analysis was unreadable.
    m_analysisOutput->SetMinSize( wxSize( -1, 160 ) );
    mainSizer->Add( m_analysisOutput, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 15 );

    // Bottom buttons
    wxBoxSizer* btnSizer = new wxBoxSizer( wxHORIZONTAL );
    m_exportBtn = new PWR_NEON_BUTTON( m_mainPanel, wxID_ANY, wxT( "EXPORT REPORT" ), PWR_CYAN );
    m_closeBtn = new PWR_NEON_BUTTON( m_mainPanel, wxID_CLOSE, wxT( "CLOSE" ), PWR_PINK );
    btnSizer->Add( m_exportBtn, 0, wxALL, 5 );
    btnSizer->AddStretchSpacer();
    btnSizer->Add( m_closeBtn, 0, wxALL, 5 );
    mainSizer->Add( btnSizer, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 15 );

    m_mainPanel->SetSizer( mainSizer );

    // Size from the content, and make that size the minimum. Same defect the BOM
    // Optimizer had: the fixed rows need more height than the dialog opened with, so
    // wxWidgets took the shortfall out of the only stretchable child and the analysis
    // box came up 0 px tall with the buttons clipped below it.
    //
    // The minimum is the part that matters. DIALOG_SHIM::Show() restores the size this
    // dialog was last left at, keyed by its title, well after this constructor runs, so
    // SetSize() alone is overridden - but wxWidgets clamps that restored size to the
    // minimum set here.
    wxSize fitted = mainSizer->ComputeFittingWindowSize( this );
    fitted.x = std::max( fitted.x, 900 );

    int          index = wxDisplay::GetFromWindow( aParent );
    const wxRect work = wxDisplay( index == wxNOT_FOUND ? 0u
                                                        : static_cast<unsigned>( index ) )
                                .GetClientArea();

    fitted.y = std::min( fitted.y, work.GetHeight() - 40 );

    SetSizeHints( wxSize( 700, fitted.y ), wxDefaultSize );
    SetSize( fitted );

    Layout();
    Centre( wxBOTH );

    // Animation timer
    m_animTimer = new wxTimer( this );
    Bind( wxEVT_TIMER, &DIALOG_POWER_ANALYSIS::OnAnimTimer, this );
    m_animTimer->Start( 50 );

    // Event bindings
    Bind( wxEVT_BUTTON, &DIALOG_POWER_ANALYSIS::OnAnalyzeClick, this, m_analyzeBtn->GetId() );
    Bind( wxEVT_BUTTON, &DIALOG_POWER_ANALYSIS::OnExportClick, this, m_exportBtn->GetId() );
    Bind( wxEVT_BUTTON, &DIALOG_POWER_ANALYSIS::OnCloseClick, this, m_closeBtn->GetId() );

    // Populate power rails and components
    PopulatePowerRails();
    PopulateComponentList();
    // No power estimation: current needs datasheets and an operating point, neither of
    // which is in a schematic. The rail table is filled from the connection graph above.
}

DIALOG_POWER_ANALYSIS::~DIALOG_POWER_ANALYSIS()
{
    if( m_alive )
        m_alive->store( false );
    m_requestToken++;

    if( m_animTimer )
    {
        m_animTimer->Stop();
        delete m_animTimer;
    }
}

void DIALOG_POWER_ANALYSIS::OnAnimTimer( wxTimerEvent& aEvent )
{
    m_animPhase += 0.05f;
    if( m_animPhase > 6.28318f )
        m_animPhase -= 6.28318f;

    AI_GLOW_PANEL* panel = dynamic_cast<AI_GLOW_PANEL*>( m_mainPanel );
    if( panel )
        panel->SetAnimationPhase( m_animPhase );

    float pulse = 0.5f + 0.3f * sin( m_animPhase * 2.0f );
    PWR_NEON_BUTTON* analyzeBtn = dynamic_cast<PWR_NEON_BUTTON*>( m_analyzeBtn );
    if( analyzeBtn )
        analyzeBtn->SetGlowIntensity( pulse );
    // Animate improved UI components
    m_statusIndicator->SetAnimationPhase( m_animPhase );
    m_progressBarNew->SetAnimationPhase( m_animPhase );
}

void DIALOG_POWER_ANALYSIS::PopulatePowerRails()
{
    m_railList->DeleteAllItems();

    if( !m_parent )
        return;

    SCHEMATIC& schematic = m_parent->Schematic();
    AI_CONTEXT::SCOPE scope = m_aiContextPanel ? m_aiContextPanel->GetScope() : AI_CONTEXT::SCOPE::HIERARCHY;

    // Collect power symbols and labels
    std::map<wxString, int> powerRails;

    auto addPowerLabel = [&]( const wxString& text )
    {
        if( text.StartsWith( wxT( "VCC" ) ) || text.StartsWith( wxT( "VDD" ) ) ||
            text.StartsWith( wxT( "GND" ) ) || text.StartsWith( wxT( "VSS" ) ) ||
            text.StartsWith( wxT( "+3" ) ) || text.StartsWith( wxT( "+5" ) ) ||
            text.StartsWith( wxT( "+12" ) ) || text.StartsWith( wxT( "-" ) ) )
        {
            powerRails[text]++;
        }
    };

    auto addPowerSymbol = [&]( SCH_SYMBOL* symbol, const SCH_SHEET_PATH* sheet )
    {
        if( !symbol )
            return;

        if( symbol->GetLibId().GetLibNickname().wx_str().Contains( wxT( "power" ) ) )
        {
            const SCH_SHEET_PATH* sp = sheet ? sheet : &m_parent->GetCurrentSheet();
            wxString value = symbol->GetValue( true, sp, false );
            powerRails[value]++;
        }
    };

    if( scope == AI_CONTEXT::SCOPE::SELECTION )
    {
        SELECTION& selection = m_parent->GetCurrentSelection();
        for( EDA_ITEM* item : selection )
        {
            if( SCH_SYMBOL* symbol = dynamic_cast<SCH_SYMBOL*>( item ) )
                addPowerSymbol( symbol, nullptr );
            else if( SCH_ITEM* schItem = dynamic_cast<SCH_ITEM*>( item ) )
            {
                if( schItem->Type() == SCH_LABEL_T || schItem->Type() == SCH_GLOBAL_LABEL_T )
                    addPowerLabel( static_cast<SCH_LABEL_BASE*>( schItem )->GetText() );
            }
        }
    }
    else if( scope == AI_CONTEXT::SCOPE::CURRENT_SHEET )
    {
        SCH_SCREEN* screen = m_parent->GetScreen();
        if( screen )
        {
            for( SCH_ITEM* item : screen->Items() )
            {
                if( item->Type() == SCH_SYMBOL_T )
                    addPowerSymbol( static_cast<SCH_SYMBOL*>( item ), nullptr );
                else if( item->Type() == SCH_LABEL_T || item->Type() == SCH_GLOBAL_LABEL_T )
                    addPowerLabel( static_cast<SCH_LABEL_BASE*>( item )->GetText() );
            }
        }
    }
    else
    {
        SCH_SHEET_LIST sheetList = schematic.Hierarchy();

        for( SCH_SHEET_PATH& sheet : sheetList )
        {
            SCH_SCREEN* sheetScreen = sheet.LastScreen();
            if( !sheetScreen )
                continue;

            for( SCH_ITEM* item : sheetScreen->Items() )
            {
                if( item->Type() == SCH_SYMBOL_T )
                    addPowerSymbol( static_cast<SCH_SYMBOL*>( item ), &sheet );
                else if( item->Type() == SCH_LABEL_T || item->Type() == SCH_GLOBAL_LABEL_T )
                    addPowerLabel( static_cast<SCH_LABEL_BASE*>( item )->GetText() );
            }
        }
    }

    // Everything above collected rails by matching name prefixes - "VCC", "GND", "+3"
    // and so on - which both misses rails that are named anything else and says nothing
    // about what is actually connected to them. On KiCad's pic_programmer demo it found
    // one rail; the connection graph finds four. Ask the graph instead.
    const AI_CONTEXT::SCOPE railScope =
            m_aiContextPanel ? m_aiContextPanel->GetScope() : AI_CONTEXT::SCOPE::HIERARCHY;

    m_lastStructure = POWER_ANALYZER::Analyze( m_parent, railScope );

    int idx = 0;
    int totalPins = 0;

    for( const POWER_ANALYZER::RAIL& rail : m_lastStructure.rails )
    {
        wxString driver;

        // Ground first: a ground net commonly carries a PWR_FLAG, and testing flags
        // before ground labelled GND as "PWR_FLAG only", which reads as a rail with no
        // real supply rather than as the reference it is.
        if( rail.isGround )
        {
            driver = wxT( "-" );
        }
        else if( !rail.sources.empty() )
        {
            for( const POWER_ANALYZER::PIN_REF& src : rail.sources )
            {
                driver += ( driver.IsEmpty() ? wxT( "" ) : wxT( ", " ) )
                          + wxString::Format( wxT( "%s.%s" ), src.reference, src.pinNumber );
            }
        }
        else if( !rail.flags.empty() )
        {
            driver = wxT( "PWR_FLAG only" );
        }
        else
        {
            driver = wxT( "NONE" );
        }

        wxString caps;

        for( const wxString& cap : rail.decouplingCaps )
            caps += ( caps.IsEmpty() ? wxT( "" ) : wxT( ", " ) ) + cap;

        if( caps.IsEmpty() )
            caps = rail.isGround ? wxT( "-" ) : wxT( "none" );

        // Status reflects the structural findings, not a comparison against an invented
        // power figure. Ground is never "failing" for want of a source.
        wxString status = wxT( "OK" );

        if( !rail.isGround )
        {
            if( rail.sources.empty() && rail.flags.empty() )
                status = wxT( "NO SOURCE" );
            else if( rail.icCount > 0 && rail.decouplingCaps.empty() )
                status = wxT( "NO CAPS" );
            else if( rail.sources.empty() )
                status = wxT( "OFF-SHEET" );
        }

        // Short name: net names arrive decorated with their sheet path, and a column of
        // "/pic_sockets/VCC_PIC" truncated to "/pic_sockets/VC..." tells the reader
        // nothing about which rail it is.
        wxString shortName = rail.name;

        if( shortName.Contains( wxT( "/" ) ) )
            shortName = shortName.AfterLast( '/' );

        // %zu is not dependable through wxString::Format - it produced "13V" in the pin
        // column of the VPP row, which read as a voltage and was a formatting artefact.
        // Cast and use %d.
        const long item = m_railList->InsertItem( idx, shortName );
        m_railList->SetItem( item, 1, wxString::Format( wxT( "%d" ), (int) rail.pins.size() ) );
        m_railList->SetItem( item, 2, driver );
        m_railList->SetItem( item, 3, wxString::Format( wxT( "%d" ), rail.icCount ) );
        m_railList->SetItem( item, 4, caps );
        m_railList->SetItem( item, 5, status );

        totalPins += (int) rail.pins.size();
        idx++;
    }

    m_summaryLabel->SetLabel( wxString::Format(
            wxT( "%d rail(s), %d pins - read from the connection graph" ), idx, totalPins ) );
}

wxString DIALOG_POWER_ANALYSIS::ExtractPowerData()
{
    wxString powerData;

    if( !m_parent )
        return powerData;

    SCHEMATIC& schematic = m_parent->Schematic();
    AI_CONTEXT::SCOPE scope = m_aiContextPanel ? m_aiContextPanel->GetScope() : AI_CONTEXT::SCOPE::HIERARCHY;

    powerData += wxT( "POWER DISTRIBUTION ANALYSIS DATA\n" );
    powerData += wxT( "================================\n\n" );

    // Power symbols
    powerData += wxT( "POWER RAILS:\n" );
    std::map<wxString, std::vector<wxString>> powerConnections;
    std::vector<wxString>                    consumerLines;

    auto processSymbol = [&]( SCH_SYMBOL* symbol, const SCH_SHEET_PATH* sheet )
    {
        if( !symbol )
            return;

        const SCH_SHEET_PATH* sp = sheet ? sheet : &m_parent->GetCurrentSheet();

        if( symbol->GetLibId().GetLibNickname().wx_str().Contains( wxT( "power" ) ) )
        {
            wxString value = symbol->GetValue( true, sp, false );
            powerConnections[value].push_back( symbol->GetRef( sp ) );
            return;
        }

        wxString ref = symbol->GetRef( sp );
        wxString value = symbol->GetValue( true, sp, false );
        wxString lib = symbol->GetLibId().GetLibItemName().wx_str();
        consumerLines.push_back( wxString::Format( wxT( "- %s (%s): %s\n" ), ref, value, lib ) );
    };

    if( scope == AI_CONTEXT::SCOPE::SELECTION )
    {
        SELECTION& selection = m_parent->GetCurrentSelection();
        for( EDA_ITEM* item : selection )
        {
            if( SCH_SYMBOL* symbol = dynamic_cast<SCH_SYMBOL*>( item ) )
                processSymbol( symbol, nullptr );
        }
    }
    else if( scope == AI_CONTEXT::SCOPE::CURRENT_SHEET )
    {
        SCH_SCREEN* screen = m_parent->GetScreen();
        if( screen )
        {
            for( SCH_ITEM* item : screen->Items().OfType( SCH_SYMBOL_T ) )
                processSymbol( static_cast<SCH_SYMBOL*>( item ), nullptr );
        }
    }
    else
    {
        SCH_SHEET_LIST sheetList = schematic.Hierarchy();
        for( SCH_SHEET_PATH& sheet : sheetList )
        {
            SCH_SCREEN* sheetScreen = sheet.LastScreen();
            if( !sheetScreen )
                continue;

            for( SCH_ITEM* item : sheetScreen->Items().OfType( SCH_SYMBOL_T ) )
                processSymbol( static_cast<SCH_SYMBOL*>( item ), &sheet );
        }
    }

    for( auto& pair : powerConnections )
    {
        powerData += wxString::Format( wxT( "- %s: %zu connections\n" ), pair.first, pair.second.size() );
    }

    // Components that consume power
    powerData += wxT( "\nPOWER CONSUMING COMPONENTS:\n" );
    for( const wxString& line : consumerLines )
        powerData += line;

    return powerData;
}

wxString DIALOG_POWER_ANALYSIS::CaptureSchematicImage()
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

wxString DIALOG_POWER_ANALYSIS::AnalyzePower( const wxString& aPowerData )
{
    AI_PROVIDER_MANAGER& manager = AI_PROVIDER_MANAGER::Instance();
    auto provider = manager.GetCurrentProvider();

    if( !provider || !provider->IsConfigured() )
    {
        return wxT( "ERROR: No AI provider configured.\n\n" )
               wxT( "Please configure an AI provider in the AI Assistant dialog first.\n" )
               wxT( "Go to Tools > AI Assistant and click CONFIG to set up your API key." );
    }

    wxString prompt = AI_CONTEXT::GroundingRules()
                      + wxT( "You are an expert power electronics engineer reviewing the "
                             "power distribution of a schematic.\n\n" )
                        wxT( "WHAT YOU HAVE: rail names, the nets they reach, the "
                             "components on them with their values and footprints, and a "
                             "picture of the drawing.\n" )
                        wxT( "WHAT YOU DO NOT HAVE: datasheets, operating conditions, "
                             "clock rates, duty cycles or supply-current figures for any "
                             "part. You therefore cannot calculate the current a rail "
                             "draws, and must not try to derive one.\n\n" )
                        wxT( "The rail structure below has ALREADY BEEN COMPUTED from the "
                             "schematic's connection graph. It is exact. Do not recompute "
                             "it, do not contradict it, and do not work out which parts "
                             "are on which rail - that is settled.\n\n" )
                        wxT( "Your job is judgement, not enumeration:\n" )
                        wxT( "- Say which of the listed findings matters most, and why it "
                             "would actually bite in this circuit.\n" )
                        wxT( "- Add anything the structural checks cannot see: a "
                             "regulator that needs a specific capacitor its datasheet "
                             "demands, a rail whose expected voltage looks wrong for the "
                             "parts on it, a decoupling arrangement that is present but "
                             "inadequate.\n" )
                        wxT( "- Be brief. A short answer that names the one real problem "
                             "beats a long one that restates the table.\n\n" );

    prompt += aPowerData;

    prompt += wxT( "\n\nReturn your response as JSON only (no Markdown, no code fences). " )
              wxT( "Use this schema:\n\n" )
              wxT( "{\n" )
              wxT( "  \"summary\": \"...\",\n" )
              wxT( "  \"assumptions\": [\"...\"],\n" )
              wxT( "  \"rails\": [\n" )
              wxT( "    {\n" )
              wxT( "      \"rail_name\": \"3V3\",\n" )
              wxT( "      \"expected_voltage\": \"3.3V\",\n" )
              wxT( "      \"estimated_current_ma\": null,\n" )
              wxT( "      \"status\": \"review\",\n" )
              wxT( "      \"notes\": \"...\"\n" )
              wxT( "    }\n" )
              wxT( "  ],\n" )
              wxT( "  \"issues_found\": [\"...\"],\n" )
              wxT( "  \"recommendations\": [\"...\"],\n" )
              wxT( "  \"notes\": \"...\"\n" )
              wxT( "}\n\n" )
              wxT( "Rules:\n" )
              wxT( "- status must be one of: pass, fail, review.\n" )
              wxT( "- rail_name must match a rail name from the provided data (exactly).\n" )
              // The old prompt showed a worked number here and asked for one per rail.
              // With no datasheet or operating point to work from there is nothing to
              // compute it from, and the model would reason itself in circles trying:
              // measured, it spent an entire 24576-token budget on internal reasoning and
              // never emitted a single character of JSON. Permission to answer null is
              // what lets it finish.
              wxT( "- estimated_current_ma must be null unless the schematic itself states "
                   "a current. Do not estimate, guess or infer one. Say in notes what "
                   "would be needed to determine it.\n" )
              wxT( "- Cover each rail once. Do not iterate or re-check your own working.\n" )
              wxT( "- If uncertain, set status=review and explain in notes.\n" )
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

void DIALOG_POWER_ANALYSIS::OnAnalyzeClick( wxCommandEvent& aEvent )
{
    if( m_queryInProgress )
    {
        // Soft-cancel: we cannot abort the HTTP call, but we ignore its result.
        m_requestToken++;
        m_queryInProgress = false;

        PWR_NEON_BUTTON* analyzeBtn = dynamic_cast<PWR_NEON_BUTTON*>( m_analyzeBtn );
        if( analyzeBtn )
        {
            analyzeBtn->SetLabel( wxT( ">> ANALYZE POWER <<" ) );
            analyzeBtn->SetEnabled( true );
        }

        m_statusLabel->SetLabel( wxT( "Canceled" ) );
        m_statusIndicator->SetStatus( AI_STATUS_INDICATOR::WARNING, wxT( "CANCELED" ) );
        m_progressBarNew->SetIndeterminate( false );
        m_progressBarNew->SetProgress( 0 );
        if( m_aiProviderPanel )
            m_aiProviderPanel->SetControlsEnabled( true );
        if( m_aiContextPanel )
            m_aiContextPanel->SetControlsEnabled( true );

        m_progressGauge->SetValue( 0 );
        return;
    }

    if( m_aiProviderPanel )
        m_aiProviderPanel->SetControlsEnabled( false );
    if( m_aiContextPanel )
        m_aiContextPanel->SetControlsEnabled( false );

    m_analysisOutput->SetValue( wxT( ">> EXTRACTING POWER DATA...\n" ) );
    m_progressGauge->SetValue( 20 );
    m_statusIndicator->SetStatus( AI_STATUS_INDICATOR::WORKING, wxT( "ANALYZING" ) );
    m_progressBarNew->SetIndeterminate( true );

    PWR_NEON_BUTTON* analyzeBtn1 = dynamic_cast<PWR_NEON_BUTTON*>( m_analyzeBtn );
    if( analyzeBtn1 )
    {
        analyzeBtn1->SetLabel( wxT( "CANCEL" ) );
        analyzeBtn1->SetEnabled( true );
    }

    m_queryInProgress = true;
    std::uint64_t token = ++m_requestToken;
    std::shared_ptr<std::atomic<bool>> alive = m_alive;
    wxYield();

    if( token != m_requestToken.load() )
        return; // canceled/superseded before starting

    wxString powerData = ExtractPowerData();

    PopulatePowerRails();
    PopulateComponentList();
    // No power estimation: current needs datasheets and an operating point, neither of
    // which is in a schematic. The rail table is filled from the connection graph above.

    // Compute the structure first, and show it before any model is consulted.
    //
    // Rail membership, sources and missing decoupling are graph problems with exact
    // answers. Asking a language model for them was both slower and unreliable - it had
    // no connectivity in its prompt at all, and spent whole token budgets reasoning
    // toward an answer it could not reach. Now the facts are on screen whether or not a
    // provider is configured, reachable, or in the mood.
    const AI_CONTEXT::SCOPE scope =
            m_aiContextPanel ? m_aiContextPanel->GetScope() : AI_CONTEXT::SCOPE::HIERARCHY;

    m_lastStructure = POWER_ANALYZER::Analyze( m_parent, scope );
    m_analysisOutput->SetValue( POWER_ANALYZER::FormatReport( m_lastStructure ) );
    wxYield();

    AI_PROVIDER_MANAGER& manager = AI_PROVIDER_MANAGER::Instance();
    auto provider = manager.GetCurrentProvider();

    if( !provider || !provider->IsConfigured() )
    {
        m_queryInProgress = false;

        PWR_NEON_BUTTON* analyzeBtn2 = dynamic_cast<PWR_NEON_BUTTON*>( m_analyzeBtn );
        if( analyzeBtn2 )
        {
            analyzeBtn2->SetLabel( wxT( ">> ANALYZE POWER <<" ) );
            analyzeBtn2->SetEnabled( true );
        }

        if( m_aiProviderPanel )
            m_aiProviderPanel->SetControlsEnabled( true );
        if( m_aiContextPanel )
            m_aiContextPanel->SetControlsEnabled( true );

        // Not an error any more. The structural analysis above is already on screen and
        // is the substance of this dialog; a provider only adds commentary on top.
        m_analysisOutput->AppendText(
                wxT( "\n---\n"
                     "No AI provider is configured, so there is no commentary on these "
                     "findings. The analysis above needed none - it is computed from the "
                     "schematic. Set a provider under CONFIG if you want them "
                     "prioritised and explained.\n" ) );
        m_statusIndicator->SetStatus( AI_STATUS_INDICATOR::SUCCESS, wxT( "ANALYSIS COMPLETE" ) );
        m_progressBarNew->SetIndeterminate( false );
        m_progressBarNew->SetProgress( 100 );
        m_progressGauge->SetValue( 100 );
        m_statusLabel->SetLabel( wxT( "Analysis complete (no AI commentary)" ) );
        return;
    }

    wxString prompt = AI_CONTEXT::GroundingRules()
                      + wxT( "You are an expert power electronics engineer reviewing the "
                             "power distribution of a schematic.\n\n" )
                        wxT( "WHAT YOU HAVE: rail names, the nets they reach, the "
                             "components on them with their values and footprints, and a "
                             "picture of the drawing.\n" )
                        wxT( "WHAT YOU DO NOT HAVE: datasheets, operating conditions, "
                             "clock rates, duty cycles or supply-current figures for any "
                             "part. You therefore cannot calculate the current a rail "
                             "draws, and must not try to derive one.\n\n" )
                        wxT( "The rail structure below has ALREADY BEEN COMPUTED from the "
                             "schematic's connection graph. It is exact. Do not recompute "
                             "it, do not contradict it, and do not work out which parts "
                             "are on which rail - that is settled.\n\n" )
                        wxT( "Your job is judgement, not enumeration:\n" )
                        wxT( "- Say which of the listed findings matters most, and why it "
                             "would actually bite in this circuit.\n" )
                        wxT( "- Add anything the structural checks cannot see: a "
                             "regulator that needs a specific capacitor its datasheet "
                             "demands, a rail whose expected voltage looks wrong for the "
                             "parts on it, a decoupling arrangement that is present but "
                             "inadequate.\n" )
                        wxT( "- Be brief. A short answer that names the one real problem "
                             "beats a long one that restates the table.\n\n" );

    // The computed structure leads, because it is the part that is certain. The old
    // component dump follows it as background - on its own it carried no connectivity at
    // all, which is what left the model with nothing to reason from.
    prompt += POWER_ANALYZER::FormatForAI( m_lastStructure );
    prompt += wxT( "\nCOMPONENT LIST (background, no connectivity implied):\n" );
    prompt += powerData;

    prompt += wxT( "\n\nReturn your response as JSON only (no Markdown, no code fences). " )
              wxT( "Use this schema:\n\n" )
              wxT( "{\n" )
              wxT( "  \"summary\": \"...\",\n" )
              wxT( "  \"assumptions\": [\"...\"],\n" )
              wxT( "  \"rails\": [\n" )
              wxT( "    {\n" )
              wxT( "      \"rail_name\": \"3V3\",\n" )
              wxT( "      \"expected_voltage\": \"3.3V\",\n" )
              wxT( "      \"estimated_current_ma\": null,\n" )
              wxT( "      \"status\": \"review\",\n" )
              wxT( "      \"notes\": \"...\"\n" )
              wxT( "    }\n" )
              wxT( "  ],\n" )
              wxT( "  \"issues_found\": [\"...\"],\n" )
              wxT( "  \"recommendations\": [\"...\"],\n" )
              wxT( "  \"notes\": \"...\"\n" )
              wxT( "}\n\n" )
              wxT( "Rules:\n" )
              wxT( "- status must be one of: pass, fail, review.\n" )
              wxT( "- rail_name must match a rail name from the provided data (exactly).\n" )
              // The old prompt showed a worked number here and asked for one per rail.
              // With no datasheet or operating point to work from there is nothing to
              // compute it from, and the model would reason itself in circles trying:
              // measured, it spent an entire 24576-token budget on internal reasoning and
              // never emitted a single character of JSON. Permission to answer null is
              // what lets it finish.
              wxT( "- estimated_current_ma must be null unless the schematic itself states "
                   "a current. Do not estimate, guess or infer one. Say in notes what "
                   "would be needed to determine it.\n" )
              wxT( "- Cover each rail once. Do not iterate or re-check your own working.\n" )
              wxT( "- If uncertain, set status=review and explain in notes.\n" )
              wxT( "- If no issues, return an empty issues_found array.\n" );

    wxString imageBase64 = CaptureSchematicImage();

    // Keep the computed report on screen while the model is consulted. It is the result;
    // the commentary is an addition to it, and blanking it would make a slow provider
    // look like the analysis had been thrown away.
    m_analysisOutput->AppendText( wxT( "\n---\nAsking the AI to prioritise these findings...\n" ) );
    m_progressGauge->SetValue( 50 );
    m_statusLabel->SetLabel( wxT( "Querying AI provider..." ) );

    PWR_NEON_BUTTON* analyzeBtn = dynamic_cast<PWR_NEON_BUTTON*>( m_analyzeBtn );
    if( analyzeBtn )
    {
        analyzeBtn->SetLabel( wxT( "CANCEL" ) );
        analyzeBtn->SetEnabled( true );
    }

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
                             : wxString::Format( wxT( "Error from %s:\n%s" ), provider->GetName(), response.error );

        wxTheApp->CallAfter( [this, alive, token, result]()
        {
            if( !alive || !alive->load() )
                return;

            if( token != m_requestToken.load() )
                return; // canceled/superseded

            m_queryInProgress = false;

            PWR_NEON_BUTTON* analyzeBtn2 = dynamic_cast<PWR_NEON_BUTTON*>( m_analyzeBtn );
            if( analyzeBtn2 )
            {
                analyzeBtn2->SetLabel( wxT( ">> ANALYZE POWER <<" ) );
                analyzeBtn2->SetEnabled( true );
            }

            if( m_aiProviderPanel )
                m_aiProviderPanel->SetControlsEnabled( true );
            if( m_aiContextPanel )
                m_aiContextPanel->SetControlsEnabled( true );

            // Reuse existing JSON parsing + UI update logic
            json parsed;
            wxString parseError;

            if( !extractFirstJsonObject( result, parsed, parseError ) )
            {
                // The structural analysis stands on its own, so a model that fails here
                // costs the commentary and nothing else. Rebuild the report and append
                // the failure underneath it rather than replacing it with an error - the
                // useful half of this dialog no longer depends on the model at all.
                wxString out = POWER_ANALYZER::FormatReport( m_lastStructure );
                out += wxT( "\n---\nAI COMMENTARY UNAVAILABLE\n" );
                out += parseError + wxT( "\n\n" );
                out += wxT( "The provider said:\n" );
                out += result;

                m_analysisOutput->SetValue( out );
                m_progressGauge->SetValue( 100 );
                m_statusLabel->SetLabel( wxT( "Analysis complete (AI commentary failed)" ) );
                m_statusIndicator->SetStatus( AI_STATUS_INDICATOR::SUCCESS,
                                              wxT( "ANALYSIS COMPLETE" ) );
                m_progressBarNew->SetIndeterminate( false );
                m_progressBarNew->SetProgress( 100 );
                return;
            }

            // Reset rail colors and strip any previous AI tag from Status column.
            std::map<wxString, long> railRow;
            for( long i = 0; i < m_railList->GetItemCount(); i++ )
            {
                wxString name = m_railList->GetItemText( i, 0 );
                railRow[name] = i;

                wxString status = m_railList->GetItemText( i, 5 );
                int tagPos = status.Find( wxT( " | AI:" ) );
                if( tagPos != wxNOT_FOUND )
                {
                    status = status.Left( tagPos );
                    status.Trim( true ).Trim( false );
                    m_railList->SetItem( i, 5, status );
                }

                m_railList->SetItemTextColour( i, PWR_CYAN );
            }

            int failCount = 0;
            int reviewCount = 0;

            if( parsed.contains( "rails" ) && parsed["rails"].is_array() )
            {
                for( const json& r : parsed["rails"] )
                {
                    if( !r.is_object() )
                        continue;

                    wxString railName;
                    if( r.contains( "rail_name" ) && r["rail_name"].is_string() )
                        railName = wxString::FromUTF8( r["rail_name"].get<std::string>().c_str() );

                    if( railName.IsEmpty() )
                        continue;

                    auto it = railRow.find( railName );
                    if( it == railRow.end() )
                        continue;

                    long row = it->second;

                    // The model does NOT write into this table. Every column in it is read
                    // from the connection graph, and letting a reply overwrite one puts an
                    // opinion where the reader expects a fact - with no way to tell which
                    // is which afterwards.
                    //
                    // It used to write expected_voltage into column 1 and
                    // estimated_current_ma into column 3. When those columns became Pins
                    // and Loads the writer was not updated, so the model's "13V" landed in
                    // the pin count of VPP and read as a measured 13 pins. The table said
                    // 13V while the report computed from the same run said 10 pins.
                    //
                    // Its voltage and current opinions belong in the commentary below,
                    // where they are labelled as coming from a model. Only the status
                    // annotation stays here, and it is prefixed "AI:" so the source of the
                    // claim is visible in the cell itself.
                    wxString status;
                    if( r.contains( "status" ) && r["status"].is_string() )
                        status = wxString::FromUTF8( r["status"].get<std::string>().c_str() );
                    status.MakeLower();

                    if( !status.IsEmpty() )
                    {
                        wxString base = m_railList->GetItemText( row, 5 );
                        base.Trim( true ).Trim( false );
                        wxString tag = status.Upper();
                        m_railList->SetItem( row, 5, wxString::Format( wxT( "%s | AI: %s" ), base, tag ) );

                        if( status == wxT( "pass" ) )
                        {
                            m_railList->SetItemTextColour( row, PWR_GREEN );
                        }
                        else if( status == wxT( "fail" ) )
                        {
                            m_railList->SetItemTextColour( row, PWR_PINK );
                            failCount++;
                        }
                        else
                        {
                            m_railList->SetItemTextColour( row, PWR_CYAN );
                            reviewCount++;
                        }
                    }
                }
            }

            wxString summary;
            if( parsed.contains( "summary" ) && parsed["summary"].is_string() )
                summary = wxString::FromUTF8( parsed["summary"].get<std::string>().c_str() );

            wxString notes;
            if( parsed.contains( "notes" ) && parsed["notes"].is_string() )
                notes = wxString::FromUTF8( parsed["notes"].get<std::string>().c_str() );

            wxString output;
            if( !summary.IsEmpty() )
            {
                output += wxT( "SUMMARY:\n" );
                output += summary + wxT( "\n\n" );
            }

            output += wxT( "RAILS:\n" );
            if( parsed.contains( "rails" ) && parsed["rails"].is_array() && !parsed["rails"].empty() )
            {
                for( const json& r : parsed["rails"] )
                {
                    if( !r.is_object() )
                        continue;

                    wxString railName;
                    wxString v;
                    wxString status;
                    wxString n;
                    if( r.contains( "rail_name" ) && r["rail_name"].is_string() )
                        railName = wxString::FromUTF8( r["rail_name"].get<std::string>().c_str() );
                    if( r.contains( "expected_voltage" ) && r["expected_voltage"].is_string() )
                        v = wxString::FromUTF8( r["expected_voltage"].get<std::string>().c_str() );
                    if( r.contains( "status" ) && r["status"].is_string() )
                        status = wxString::FromUTF8( r["status"].get<std::string>().c_str() );
                    if( r.contains( "notes" ) && r["notes"].is_string() )
                        n = wxString::FromUTF8( r["notes"].get<std::string>().c_str() );

                    railName.Trim( true ).Trim( false );
                    v.Trim( true ).Trim( false );
                    status.Trim( true ).Trim( false );
                    n.Trim( true ).Trim( false );

                    if( railName.IsEmpty() )
                        continue;

                    wxString line = wxString::Format( wxT( "- %s" ), railName );
                    if( !v.IsEmpty() )
                        line += wxString::Format( wxT( " (%s)" ), v );
                    if( !status.IsEmpty() )
                        line += wxString::Format( wxT( " [%s]" ), status.Upper() );
                    if( !n.IsEmpty() )
                    {
                        if( n.Length() > 200 )
                            n = n.Left( 200 ) + wxT( "..." );
                        line += wxT( "  -  " ) + n;
                    }
                    output += line + wxT( "\n" );
                }
            }
            else
            {
                output += wxT( "(none)\n" );
            }

            if( parsed.contains( "assumptions" ) && parsed["assumptions"].is_array() )
            {
                output += wxT( "ASSUMPTIONS:\n" );
                int count = 0;
                for( const json& a : parsed["assumptions"] )
                {
                    if( a.is_string() )
                    {
                        output += wxString::Format( wxT( "- %s\n" ), wxString::FromUTF8( a.get<std::string>().c_str() ) );
                        count++;
                    }
                }
                if( count == 0 )
                    output += wxT( "(none)\n" );
                output += wxT( "\n" );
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
                for( const json& rec : parsed["recommendations"] )
                {
                    if( rec.is_string() )
                    {
                        output += wxString::Format( wxT( "- %s\n" ), wxString::FromUTF8( rec.get<std::string>().c_str() ) );
                        count++;
                    }
                }
                if( count == 0 )
                    output += wxT( "(none)\n" );
                output += wxT( "\n" );
            }

            if( !notes.IsEmpty() )
            {
                output += wxT( "NOTES:\n" );
                output += notes + wxT( "\n" );
            }

            // Computed facts first, AI commentary second. The commentary is an opinion
            // about the analysis, not a replacement for it, and the rail table is the
            // part the engineer can rely on - it should not disappear the moment a model
            // has something to say.
            m_analysisOutput->SetValue( POWER_ANALYZER::FormatReport( m_lastStructure )
                                        + wxT( "\n---\nAI COMMENTARY\n\n" ) + output );
            m_progressGauge->SetValue( 100 );
            m_statusLabel->SetLabel( wxT( "Analysis complete" ) );
            if( failCount > 0 )
                m_statusIndicator->SetStatus( AI_STATUS_INDICATOR::WARNING, wxT( "FAILURES FOUND" ) );
            else if( reviewCount > 0 )
                m_statusIndicator->SetStatus( AI_STATUS_INDICATOR::WARNING, wxT( "NEEDS REVIEW" ) );
            else
                m_statusIndicator->SetStatus( AI_STATUS_INDICATOR::SUCCESS, wxT( "COMPLETE" ) );
            m_progressBarNew->SetIndeterminate( false );
            m_progressBarNew->SetProgress( 100 );
        } );
    } ).detach();
}


void DIALOG_POWER_ANALYSIS::OnExportClick( wxCommandEvent& aEvent )
{
    wxString content = m_analysisOutput->GetValue();
    if( content.IsEmpty() )
    {
        wxMessageBox( wxT( "No analysis to export. Run analysis first." ),
                      wxT( "Export" ), wxOK | wxICON_INFORMATION, this );
        return;
    }

    wxFileDialog dlg( this, wxT( "Export Power Analysis" ), wxEmptyString, wxT( "power_analysis.txt" ),
                      wxT( "Text files (*.txt)|*.txt|Markdown files (*.md)|*.md|All files (*.*)|*.*" ),
                      wxFD_SAVE | wxFD_OVERWRITE_PROMPT );

    if( dlg.ShowModal() == wxID_OK )
    {
        wxString filename = dlg.GetPath();
        wxFFileOutputStream output( filename );
        if( output.IsOk() )
        {
            wxString powerData = ExtractPowerData();
            wxString fullContent = powerData + wxT( "\n\n" ) + wxT( "AI POWER ANALYSIS:\n" ) +
                                   wxT( "==================\n\n" ) + content;
            output.Write( fullContent.utf8_str(), fullContent.Len() );
            m_statusLabel->SetLabel( wxT( "Exported to: " ) + filename );
        }
    }
}

void DIALOG_POWER_ANALYSIS::OnCloseClick( wxCommandEvent& aEvent )
{
    EndModal( wxID_CLOSE );
}


void DIALOG_POWER_ANALYSIS::PopulateComponentList()
{
    m_componentList->DeleteAllItems();

    if( !m_parent )
        return;

    SCHEMATIC& schematic = m_parent->Schematic();
    AI_CONTEXT::SCOPE scope = m_aiContextPanel ? m_aiContextPanel->GetScope() : AI_CONTEXT::SCOPE::HIERARCHY;

    int idx = 0;

    auto addComponent = [&]( SCH_SYMBOL* symbol, const SCH_SHEET_PATH* sheet )
    {
        if( !symbol )
            return;

        // Skip power symbols
        if( symbol->GetLibId().GetLibNickname().wx_str().Contains( wxT( "power" ) ) )
            return;

        const SCH_SHEET_PATH* sp = sheet ? sheet : &m_parent->GetCurrentSheet();

        wxString ref = symbol->GetRef( sp );
        wxString value = symbol->GetValue( true, sp, false );
        wxString lib = symbol->GetLibId().GetLibItemName().wx_str();

        // An inventory of what is on the board, from the schematic. There used to be a
        // voltage guessed from the library name and a current derived from a per-type
        // power table - both invented, neither read from this design.
        const wxString footprint = symbol->GetFootprintFieldText( true, sp, false );

        long item_idx = m_componentList->InsertItem( idx, ref );
        m_componentList->SetItem( item_idx, 1, value );
        m_componentList->SetItem( item_idx, 2, lib );
        m_componentList->SetItem( item_idx, 3, footprint );
        idx++;
    };

    if( scope == AI_CONTEXT::SCOPE::SELECTION )
    {
        SELECTION& selection = m_parent->GetCurrentSelection();
        for( EDA_ITEM* item : selection )
        {
            if( SCH_SYMBOL* symbol = dynamic_cast<SCH_SYMBOL*>( item ) )
                addComponent( symbol, nullptr );
        }
    }
    else if( scope == AI_CONTEXT::SCOPE::CURRENT_SHEET )
    {
        SCH_SCREEN* screen = m_parent->GetScreen();
        if( screen )
        {
            for( SCH_ITEM* item : screen->Items().OfType( SCH_SYMBOL_T ) )
                addComponent( static_cast<SCH_SYMBOL*>( item ), nullptr );
        }
    }
    else
    {
        SCH_SHEET_LIST sheetList = schematic.Hierarchy();
        for( SCH_SHEET_PATH& sheet : sheetList )
        {
            SCH_SCREEN* sheetScreen = sheet.LastScreen();
            if( !sheetScreen )
                continue;

            for( SCH_ITEM* item : sheetScreen->Items().OfType( SCH_SYMBOL_T ) )
                addComponent( static_cast<SCH_SYMBOL*>( item ), &sheet );
        }
    }
}

