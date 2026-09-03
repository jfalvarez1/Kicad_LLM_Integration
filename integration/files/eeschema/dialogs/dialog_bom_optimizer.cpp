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

#include <dialogs/dialog_bom_optimizer.h>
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
#include <sch_commit.h>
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
#include <ai/ai_context.h>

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
#include <algorithm>
#include <map>
#include <sstream>
#include <set>
#include <thread>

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
static const wxColour SYNTH_DARK( 15, 5, 30 );
static const wxColour SYNTH_PURPLE( 139, 0, 255 );
static const wxColour SYNTH_PINK( 255, 0, 128 );
static const wxColour SYNTH_CYAN( 0, 255, 255 );
static const wxColour SYNTH_YELLOW( 255, 255, 0 );
static const wxColour SYNTH_GRID( 40, 20, 60 );

// Custom panel with synthwave background


// Neon-styled button
class BOM_NEON_BUTTON : public wxPanel
{
public:
    BOM_NEON_BUTTON( wxWindow* parent, wxWindowID id, const wxString& label,
                     const wxColour& glowColor = SYNTH_PINK )
        : wxPanel( parent, id ), m_label( label ), m_glowColor( glowColor ),
          m_hover( false ), m_glowIntensity( 0.5f ), m_enabled( true )
    {
        SetMinSize( wxSize( 120, 40 ) );
        SetBackgroundStyle( wxBG_STYLE_PAINT );
        Bind( wxEVT_PAINT, &BOM_NEON_BUTTON::OnPaint, this );
        Bind( wxEVT_ERASE_BACKGROUND, &BOM_NEON_BUTTON::OnEraseBackground, this );
        Bind( wxEVT_ENTER_WINDOW, &BOM_NEON_BUTTON::OnMouseEnter, this );
        Bind( wxEVT_LEAVE_WINDOW, &BOM_NEON_BUTTON::OnMouseLeave, this );
        Bind( wxEVT_LEFT_DOWN, &BOM_NEON_BUTTON::OnClick, this );
    }

    void SetGlowIntensity( float intensity ) { m_glowIntensity = intensity; Refresh( false ); }
    void SetEnabled( bool enabled ) { m_enabled = enabled; Refresh( false ); }

private:
    void OnEraseBackground( wxEraseEvent& evt ) {}

    void OnPaint( wxPaintEvent& evt )
    {
        wxAutoBufferedPaintDC dc( this );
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

    void OnMouseEnter( wxMouseEvent& evt ) { m_hover = true; Refresh( false ); }
    void OnMouseLeave( wxMouseEvent& evt ) { m_hover = false; Refresh( false ); }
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
class BOM_SYNTH_LABEL : public wxWindow
{
public:
    BOM_SYNTH_LABEL( wxWindow* parent, wxWindowID id, const wxString& label,
                     const wxPoint& pos = wxDefaultPosition, const wxSize& size = wxDefaultSize )
        // Opaque on purpose - see AI_TRANSPARENT_LABEL in ai_ui_components.h.
        : wxWindow( parent, id, pos, size ),
          m_label( label ), m_foreground( *wxWHITE )
    {
        m_font = parent->GetFont();
        SetBackgroundStyle( wxBG_STYLE_PAINT );
        Bind( wxEVT_PAINT, &BOM_SYNTH_LABEL::OnPaint, this );
        Bind( wxEVT_ERASE_BACKGROUND, &BOM_SYNTH_LABEL::OnEraseBackground, this );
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
        wxClientDC dc( const_cast<BOM_SYNTH_LABEL*>( this ) );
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

DIALOG_BOM_OPTIMIZER::DIALOG_BOM_OPTIMIZER( SCH_EDIT_FRAME* aParent ) :
        DIALOG_SHIM( aParent, wxID_ANY, wxT( "AI BOM OPTIMIZER" ), wxDefaultPosition,
                     wxSize( 900, 870 ), wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER ),
        m_parent( aParent ),
        m_animPhase( 0.0f )
{
    SetSizeHints( wxSize( 700, 550 ), wxDefaultSize );
    m_changesList = nullptr;
    m_lastAnalysisScope = AI_CONTEXT::SCOPE::HIERARCHY;

    m_alive = std::make_shared<std::atomic<bool>>( true );
    m_requestToken = 0;
    m_queryInProgress = false;

    m_mainPanel = new AI_GLOW_PANEL( this, true, true );

    wxBoxSizer* dialogSizer = new wxBoxSizer( wxVERTICAL );
    dialogSizer->Add( m_mainPanel, 1, wxEXPAND );
    SetSizer( dialogSizer );

    wxBoxSizer* mainSizer = new wxBoxSizer( wxVERTICAL );

    // Reserve the decorative band AI_GLOW_PANEL paints across the top, so no
    // control is laid out over the sun or the grid.
    mainSizer->AddSpacer( AI_GLOW_PANEL::SceneBandHeight() );

    // Title - using BOM_SYNTH_LABEL for true transparency on Windows
    BOM_SYNTH_LABEL* titleLabel = new BOM_SYNTH_LABEL( m_mainPanel, wxID_ANY, wxT( "BOM OPTIMIZER" ) );
    wxFont titleFont = titleLabel->GetFont();
    titleFont.SetPointSize( 18 );
    titleFont.SetWeight( wxFONTWEIGHT_BOLD );
    titleLabel->SetFont( titleFont );
    titleLabel->SetForegroundColour( SYNTH_CYAN );
    mainSizer->Add( titleLabel, 0, wxALL | wxALIGN_CENTER_HORIZONTAL, 10 );

    BOM_SYNTH_LABEL* subtitle = new BOM_SYNTH_LABEL( m_mainPanel, wxID_ANY, wxT( "[ AI-POWERED BILL OF MATERIALS ANALYSIS ]" ) );
    subtitle->SetForegroundColour( SYNTH_PINK );
    mainSizer->Add( subtitle, 0, wxBOTTOM | wxALIGN_CENTER_HORIZONTAL, 10 );

    // Shared provider + context panels
    m_aiProviderPanel = new PANEL_AI_PROVIDER( m_mainPanel, AI_COLORS::NEON_YELLOW );
    mainSizer->Add( m_aiProviderPanel, 0, wxALIGN_CENTER_HORIZONTAL | wxBOTTOM, 8 );

    m_aiContextPanel = new PANEL_AI_CONTEXT( m_mainPanel, AI_CONTEXT::SCOPE::HIERARCHY );
    mainSizer->Add( m_aiContextPanel, 0, wxALIGN_CENTER_HORIZONTAL | wxBOTTOM, 10 );

    // BOM List
    BOM_SYNTH_LABEL* bomLabel = new BOM_SYNTH_LABEL( m_mainPanel, wxID_ANY, wxT( "> CURRENT BOM:" ) );
    bomLabel->SetForegroundColour( SYNTH_YELLOW );
    mainSizer->Add( bomLabel, 0, wxLEFT | wxTOP, 15 );

    m_bomList = new wxListCtrl( m_mainPanel, wxID_ANY, wxDefaultPosition, wxSize( -1, 180 ),
                                wxLC_REPORT | wxLC_SINGLE_SEL | wxBORDER_SIMPLE );
    m_bomList->SetBackgroundColour( wxColour( 15, 5, 30 ) );
    m_bomList->SetForegroundColour( SYNTH_CYAN );
    m_bomList->InsertColumn( 0, wxT( "ID" ), wxLIST_FORMAT_CENTER, 45 );
    m_bomList->InsertColumn( 1, wxT( "Ref" ), wxLIST_FORMAT_LEFT, 60 );
    m_bomList->InsertColumn( 2, wxT( "Value" ), wxLIST_FORMAT_LEFT, 100 );
    m_bomList->InsertColumn( 3, wxT( "Footprint" ), wxLIST_FORMAT_LEFT, 150 );
    m_bomList->InsertColumn( 4, wxT( "Library" ), wxLIST_FORMAT_LEFT, 150 );
    m_bomList->InsertColumn( 5, wxT( "Qty" ), wxLIST_FORMAT_CENTER, 50 );
    mainSizer->Add( m_bomList, 0, wxEXPAND | wxLEFT | wxRIGHT, 15 );

    // Optimization options
    BOM_SYNTH_LABEL* optLabel = new BOM_SYNTH_LABEL( m_mainPanel, wxID_ANY, wxT( "> OPTIMIZATION OPTIONS:" ) );
    optLabel->SetForegroundColour( SYNTH_YELLOW );
    mainSizer->Add( optLabel, 0, wxLEFT | wxTOP, 15 );

    wxBoxSizer* optSizer = new wxBoxSizer( wxHORIZONTAL );

    m_chkConsolidate = new wxCheckBox( m_mainPanel, wxID_ANY, wxT( "Value Consolidation" ) );
    m_chkConsolidate->SetValue( true );
    m_chkConsolidate->SetForegroundColour( SYNTH_CYAN );

    m_chkCostOptimize = new wxCheckBox( m_mainPanel, wxID_ANY, wxT( "Cost Optimization" ) );
    m_chkCostOptimize->SetValue( true );
    m_chkCostOptimize->SetForegroundColour( SYNTH_CYAN );

    m_chkAvailability = new wxCheckBox( m_mainPanel, wxID_ANY, wxT( "Availability Check" ) );
    m_chkAvailability->SetValue( true );
    m_chkAvailability->SetForegroundColour( SYNTH_CYAN );

    m_chkObsolete = new wxCheckBox( m_mainPanel, wxID_ANY, wxT( "Obsolete Parts Warning" ) );
    m_chkObsolete->SetValue( true );
    m_chkObsolete->SetForegroundColour( SYNTH_CYAN );

    optSizer->Add( m_chkConsolidate, 0, wxALL, 5 );
    optSizer->Add( m_chkCostOptimize, 0, wxALL, 5 );
    optSizer->Add( m_chkAvailability, 0, wxALL, 5 );
    optSizer->Add( m_chkObsolete, 0, wxALL, 5 );
    mainSizer->Add( optSizer, 0, wxLEFT | wxRIGHT, 15 );

    // Analyze button
    m_analyzeBtn = new BOM_NEON_BUTTON( m_mainPanel, wxID_ANY, wxT( ">> ANALYZE BOM <<" ), SYNTH_PINK );
    m_analyzeBtn->SetMinSize( wxSize( 200, 45 ) );
    mainSizer->Add( m_analyzeBtn, 0, wxALIGN_CENTER_HORIZONTAL | wxTOP | wxBOTTOM, 10 );

    // Progress
    m_progressGauge = new wxGauge( m_mainPanel, wxID_ANY, 100, wxDefaultPosition, wxSize( -1, 8 ) );
    mainSizer->Add( m_progressGauge, 0, wxEXPAND | wxLEFT | wxRIGHT, 15 );

    // Improved UI components
    m_statusIndicator = new AI_STATUS_INDICATOR( m_mainPanel );
    m_statusIndicator->SetStatus( AI_STATUS_INDICATOR::READY );
    mainSizer->Add( m_statusIndicator, 0, wxALIGN_CENTER_HORIZONTAL | wxTOP, 8 );

    m_progressBarNew = new AI_PROGRESS_BAR( m_mainPanel, AI_COLORS::NEON_YELLOW );
    m_progressBarNew->SetProgress( 0 );
    mainSizer->Add( m_progressBarNew, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 15 );

    m_statusLabel = new wxStaticText( m_mainPanel, wxID_ANY, wxT( "Ready" ) );
    m_statusLabel->SetForegroundColour( wxColour( 0, 255, 180 ) );
    mainSizer->Add( m_statusLabel, 0, wxLEFT | wxTOP, 15 );

    // Proposed changes (structured AI output)
    BOM_SYNTH_LABEL* changesLabel = new BOM_SYNTH_LABEL( m_mainPanel, wxID_ANY, wxT( "> PROPOSED CHANGES:" ) );
    changesLabel->SetForegroundColour( SYNTH_YELLOW );
    mainSizer->Add( changesLabel, 0, wxLEFT | wxTOP, 15 );

    m_changesList = new wxCheckListBox( m_mainPanel, wxID_ANY, wxDefaultPosition, wxSize( -1, 120 ) );
    m_changesList->SetBackgroundColour( wxColour( 10, 3, 20 ) );
    m_changesList->SetForegroundColour( wxColour( 0, 255, 180 ) );
    wxFont changesFont( 9, wxFONTFAMILY_TELETYPE, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_NORMAL );
    m_changesList->SetFont( changesFont );
    mainSizer->Add( m_changesList, 0, wxEXPAND | wxLEFT | wxRIGHT, 15 );

    // Suggestions output
    BOM_SYNTH_LABEL* sugLabel = new BOM_SYNTH_LABEL( m_mainPanel, wxID_ANY, wxT( "> AI SUGGESTIONS:" ) );
    sugLabel->SetForegroundColour( SYNTH_YELLOW );
    mainSizer->Add( sugLabel, 0, wxLEFT | wxTOP, 15 );

    m_suggestionsOutput = new wxTextCtrl( m_mainPanel, wxID_ANY, wxEmptyString, wxDefaultPosition,
                                          wxDefaultSize, wxTE_MULTILINE | wxTE_READONLY | wxBORDER_SIMPLE );
    m_suggestionsOutput->SetBackgroundColour( wxColour( 10, 3, 20 ) );
    m_suggestionsOutput->SetForegroundColour( wxColour( 0, 255, 180 ) );
    wxFont monoFont( 9, wxFONTFAMILY_TELETYPE, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_NORMAL );
    m_suggestionsOutput->SetFont( monoFont );

    // A floor, so this box cannot be the one that absorbs a height shortfall. It is the
    // only child with a stretch proportion, so without a minimum wxWidgets hands it
    // whatever is left over - which was nothing, and the analysis was unreadable.
    m_suggestionsOutput->SetMinSize( wxSize( -1, 160 ) );
    mainSizer->Add( m_suggestionsOutput, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 15 );

    // Bottom buttons
    wxBoxSizer* btnSizer = new wxBoxSizer( wxHORIZONTAL );
    m_exportBtn = new BOM_NEON_BUTTON( m_mainPanel, wxID_ANY, wxT( "EXPORT" ), SYNTH_CYAN );
    m_applyBtn = new BOM_NEON_BUTTON( m_mainPanel, wxID_ANY, wxT( "APPLY" ), SYNTH_PURPLE );
    m_closeBtn = new BOM_NEON_BUTTON( m_mainPanel, wxID_CLOSE, wxT( "CLOSE" ), SYNTH_PINK );
    m_applyBtn->Enable( false );
    btnSizer->Add( m_exportBtn, 0, wxALL, 5 );
    btnSizer->Add( m_applyBtn, 0, wxALL, 5 );
    btnSizer->AddStretchSpacer();
    btnSizer->Add( m_closeBtn, 0, wxALL, 5 );
    mainSizer->Add( btnSizer, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 15 );

    m_mainPanel->SetSizer( mainSizer );

    // Size the dialog from its own content rather than from a guessed constant.
    //
    // The fixed rows - BOM table, options, ANALYZE, progress, changes list, button row -
    // already need more than the 870 px this dialog used to open at. wxWidgets took the
    // shortfall out of the only stretchable child, so the suggestions box opened 0 px
    // tall and the buttons below it were clipped away: the analysis could not be read
    // and APPLY could not be reached without dragging the window taller by hand.
    wxSize fitted = mainSizer->ComputeFittingWindowSize( this );
    fitted.x = std::max( fitted.x, 900 );

    // Never taller than the screen it opens on, or it is unusable in the other
    // direction - the title bar ends up above the top of the display.
    int          index = wxDisplay::GetFromWindow( aParent );
    const wxRect work = wxDisplay( index == wxNOT_FOUND ? 0u
                                                        : static_cast<unsigned>( index ) )
                                .GetClientArea();

    fitted.y = std::min( fitted.y, work.GetHeight() - 40 );

    // The minimum height has to be the real content height, and this is the only part
    // that sticks. DIALOG_SHIM::Show() restores whatever size this dialog was last left
    // at, keyed by its title, and that restore happens long after this constructor - so
    // SetSize() here is advisory at best. A minimum survives it, because wxWidgets
    // clamps the restored size to it. Anyone who ran an earlier build has 900x870 saved
    // in their config, which is where the collapsed layout came from; the minimum lifts
    // them out of it without touching their settings.
    SetSizeHints( wxSize( 760, fitted.y ), wxDefaultSize );
    SetSize( fitted );

    Layout();
    Centre( wxBOTH );

    // Animation timer
    m_animTimer = new wxTimer( this );
    Bind( wxEVT_TIMER, &DIALOG_BOM_OPTIMIZER::OnAnimTimer, this );
    m_animTimer->Start( 50 );

    // Event bindings
    Bind( wxEVT_BUTTON, &DIALOG_BOM_OPTIMIZER::OnAnalyzeClick, this, m_analyzeBtn->GetId() );
    Bind( wxEVT_BUTTON, &DIALOG_BOM_OPTIMIZER::OnExportClick, this, m_exportBtn->GetId() );
    Bind( wxEVT_BUTTON, &DIALOG_BOM_OPTIMIZER::OnApplyClick, this, m_applyBtn->GetId() );
    Bind( wxEVT_BUTTON, &DIALOG_BOM_OPTIMIZER::OnCloseClick, this, m_closeBtn->GetId() );

    // Populate BOM list
    PopulateBOMList();
}

DIALOG_BOM_OPTIMIZER::~DIALOG_BOM_OPTIMIZER()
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

void DIALOG_BOM_OPTIMIZER::OnAnimTimer( wxTimerEvent& aEvent )
{
    m_animPhase += 0.05f;
    if( m_animPhase > 6.28318f )
        m_animPhase -= 6.28318f;

    AI_GLOW_PANEL* panel = dynamic_cast<AI_GLOW_PANEL*>( m_mainPanel );
    if( panel )
        panel->SetAnimationPhase( m_animPhase );

    float pulse = 0.5f + 0.3f * sin( m_animPhase * 2.0f );
    BOM_NEON_BUTTON* analyzeBtn = dynamic_cast<BOM_NEON_BUTTON*>( m_analyzeBtn );
    if( analyzeBtn )
        analyzeBtn->SetGlowIntensity( pulse );
    // Animate improved UI components
    m_statusIndicator->SetAnimationPhase( m_animPhase );
    m_progressBarNew->SetAnimationPhase( m_animPhase );
}

void DIALOG_BOM_OPTIMIZER::PopulateBOMList()
{
    m_bomList->DeleteAllItems();

    if( !m_parent )
        return;

    AI_CONTEXT::SCOPE scope = m_aiContextPanel ? m_aiContextPanel->GetScope() : AI_CONTEXT::SCOPE::HIERARCHY;

    if( m_lastBomGroups.empty() || m_lastAnalysisScope != scope )
        ExtractBOMData();

    int idx = 0;
    for( const BOM_GROUP& group : m_lastBomGroups )
    {
        long item = m_bomList->InsertItem( idx, wxString::Format( wxT( "%d" ), group.id ) );
        m_bomList->SetItem( item, 1, group.exampleRef );
        m_bomList->SetItem( item, 2, group.value );
        m_bomList->SetItem( item, 3, group.footprint );
        m_bomList->SetItem( item, 4, group.lib );
        m_bomList->SetItem( item, 5, wxString::Format( wxT( "%d" ), group.qty ) );
        idx++;
    }

    m_statusLabel->SetLabel( wxString::Format( wxT( "Loaded %d unique parts" ), idx ) );
}

wxString DIALOG_BOM_OPTIMIZER::ExtractBOMData()
{
    wxString bomData;

    if( !m_parent )
        return bomData;

    SCHEMATIC& schematic = m_parent->Schematic();
    AI_CONTEXT::SCOPE scope = m_aiContextPanel ? m_aiContextPanel->GetScope() : AI_CONTEXT::SCOPE::HIERARCHY;

    struct GROUP_TMP
    {
        wxString              value;
        wxString              footprint;
        wxString              lib;
        int                   qty = 0;
        std::vector<wxString> refs;
    };

    std::map<wxString, GROUP_TMP> groups;

    auto addSymbolToGroups = [&]( SCH_SYMBOL* symbol, const SCH_SHEET_PATH* sheet )
    {
        if( !symbol )
            return;

        if( symbol->GetLibId().GetLibNickname().wx_str().Contains( wxT( "power" ) ) )
            return;

        const SCH_SHEET_PATH* sp = sheet ? sheet : &m_parent->GetCurrentSheet();

        wxString ref = symbol->GetRef( sp );
        wxString value = symbol->GetValue( true, sp, false );
        wxString footprint = symbol->GetFootprintFieldText( true, sp, false );
        wxString lib = symbol->GetLibId().GetLibItemName().wx_str();

        wxString key = value + wxT( "|" ) + footprint + wxT( "|" ) + lib;
        GROUP_TMP& g = groups[key];
        if( g.qty == 0 )
        {
            g.value = value;
            g.footprint = footprint;
            g.lib = lib;
        }
        g.qty++;
        g.refs.push_back( ref );
    };

    if( scope == AI_CONTEXT::SCOPE::SELECTION )
    {
        SELECTION& selection = m_parent->GetCurrentSelection();
        for( EDA_ITEM* item : selection )
        {
            if( SCH_SYMBOL* symbol = dynamic_cast<SCH_SYMBOL*>( item ) )
                addSymbolToGroups( symbol, nullptr );
        }
    }
    else if( scope == AI_CONTEXT::SCOPE::CURRENT_SHEET )
    {
        SCH_SCREEN* screen = m_parent->GetScreen();
        if( screen )
        {
            for( SCH_ITEM* item : screen->Items().OfType( SCH_SYMBOL_T ) )
                addSymbolToGroups( static_cast<SCH_SYMBOL*>( item ), nullptr );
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
                addSymbolToGroups( static_cast<SCH_SYMBOL*>( item ), &sheet );
        }
    }

    // Persist groups for Apply and for consistent group IDs.
    m_lastBomGroups.clear();
    m_lastAnalysisScope = scope;

    int groupId = 1;
    for( const auto& [key, g] : groups )
    {
        BOM_GROUP grp;
        grp.id = groupId++;
        grp.key = key;
        grp.exampleRef = g.refs.empty() ? wxEmptyString : g.refs.front();
        grp.value = g.value;
        grp.footprint = g.footprint;
        grp.lib = g.lib;
        grp.qty = g.qty;
        m_lastBomGroups.push_back( grp );
    }

    auto scopeName = [&]() -> wxString
    {
        switch( scope )
        {
        case AI_CONTEXT::SCOPE::SELECTION:     return wxT( "Selection" );
        case AI_CONTEXT::SCOPE::CURRENT_SHEET: return wxT( "Current Sheet" );
        case AI_CONTEXT::SCOPE::HIERARCHY:     return wxT( "Hierarchy" );
        case AI_CONTEXT::SCOPE::WHOLE_PROJECT: return wxT( "Whole Project" );
        default:                               return wxT( "Unknown" );
        }
    };

    bomData += wxT( "BOM GROUPS (for AI reference):\n" );
    bomData += wxT( "=============================\n" );
    bomData += wxString::Format( wxT( "Scope: %s\n\n" ), scopeName() );
    bomData += wxT( "GroupID | Value | Footprint | Library | Qty | ExampleRefs\n" );
    bomData += wxT( "--------|-------|-----------|---------|-----|-----------\n" );

    for( const BOM_GROUP& grp : m_lastBomGroups )
    {
        auto it = groups.find( grp.key );
        if( it == groups.end() )
            continue;

        const GROUP_TMP& g = it->second;

        wxString refs;
        size_t maxRefs = 6;
        for( size_t i = 0; i < g.refs.size() && i < maxRefs; i++ )
        {
            if( i > 0 )
                refs += wxT( "," );
            refs += g.refs[i];
        }
        if( g.refs.size() > maxRefs )
            refs += wxT( ",..." );

        bomData += wxString::Format( wxT( "%d | %s | %s | %s | %d | %s\n" ),
                                     grp.id, grp.value, grp.footprint, grp.lib, grp.qty, refs );
    }

    bomData += wxString::Format( wxT( "\nTotal unique parts: %zu\n" ), groups.size() );

    return bomData;
}

wxString DIALOG_BOM_OPTIMIZER::CaptureSchematicImage()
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

wxString DIALOG_BOM_OPTIMIZER::AnalyzeBOM( const wxString& aBomData, const wxString& aOptType )
{
    AI_PROVIDER_MANAGER& manager = AI_PROVIDER_MANAGER::Instance();
    auto provider = manager.GetCurrentProvider();

    if( !provider || !provider->IsConfigured() )
    {
        return wxT( "ERROR: No AI provider configured.\n\n" )
               wxT( "Please configure an AI provider in the AI Assistant dialog first.\n" )
               wxT( "Go to Tools > AI Assistant and click CONFIG to set up your API key." );
    }

    wxString prompt = AI_CONTEXT::GroundingRules() + wxT( "You are an expert electronics engineer reviewing a bill of materials.\n\n" )
                      wxT( "WHAT YOU HAVE: reference designators, values, footprints and "
                           "quantities taken from the schematic.\n" )
                      wxT( "WHAT YOU DO NOT HAVE: prices, stock levels, lead times or "
                           "lifecycle status. Never state a price, a stock figure or a "
                           "lifecycle status as fact, and never invent a manufacturer part "
                           "number.\n\n" )
                      wxT( "Your goal is to REDUCE THE NUMBER OF DISTINCT LINE ITEMS "
                           "without changing how the circuit behaves.\n\n" );

    prompt += aBomData;

    prompt += wxT( "\n\nProvide analysis for the following:\n" );

    if( m_chkConsolidate->IsChecked() )
    {
        prompt += wxT( "\n1. CONSOLIDATION - work from what the data shows:\n" )
                  wxT( "   - Exact duplicates: the same value in the same footprint under "
                       "several references is ALREADY one line item. Say so; do not count "
                       "it as a saving.\n" )
                  wxT( "   - Near values: values close enough that one standard E-series "
                       "value serves all, e.g. 4.7k/4.99k/5.1k -> 4.7k. Name the affected "
                       "references and give the resulting deviation as a percentage.\n" )
                  wxT( "   - Package fragmentation: one value carried in several "
                       "footprints. Unifying the package removes a line item and a reel.\n" )
                  wxT( "   - Capacitors: prefer one dielectric and one voltage rating, "
                       "rounded UP, over several ratings of the same capacitance.\n" )
                  wxT( "   - Resistors: standardise tolerance and power rating upward "
                       "where the schematic does not demand tighter.\n" )
                  wxT( "   - State the distinct line-item count before and after.\n" )
                  wxT( "   - Say explicitly where consolidating would be WRONG: a timing, "
                       "divider, filter or current-sense value is deliberate and must be "
                       "left alone. If you cannot tell whether a value is deliberate, say "
                       "that rather than merging it.\n" );
    }

    if( m_chkCostOptimize->IsChecked() )
    {
        prompt += wxT( "\n2. COST STRUCTURE - you have no pricing data, so reason structurally:\n" )
                  wxT( "   - Fewer distinct line items is the dominant lever at low "
                       "volume; setup and handling per line usually exceeds the part "
                       "cost.\n" )
                  wxT( "   - Flag component classes that are typically expensive here "
                       "(precision or low-tolerance parts, exotic dielectrics, unusual "
                       "packages) and say why, without quoting a price.\n" )
                  wxT( "   - Flag any value that looks non-preferred, since off-E-series "
                       "values usually cost more and stock worse.\n" );
    }

    if( m_chkAvailability->IsChecked() )
    {
        prompt += wxT( "\n3. SOURCING RISK - from the data only, not from stock you cannot see:\n" )
                  wxT( "   - Flag parts specified so tightly that few alternates would "
                       "fit, and say which attribute causes it.\n" )
                  wxT( "   - Flag unusual or legacy packages that narrow the supplier "
                       "field.\n" )
                  wxT( "   - Where a looser but still adequate specification would widen "
                       "the choice, say so and name the references.\n" );
    }

    if( m_chkObsolete->IsChecked() )
    {
        prompt += wxT( "\n4. OBSOLESCENCE CHECK:\n" )
                  wxT( "   - Identify any components that may be obsolete or end-of-life\n" )
                  wxT( "   - Suggest modern replacements\n" )
                  wxT( "   - Note any NRND (Not Recommended for New Designs) parts\n" );
    }

    prompt += wxT( "\n\nReturn your response as JSON only (no Markdown, no code fences). " )
              wxT( "Use this schema:\n\n" )
              wxT( "{\n" )
              wxT( "  \"summary\": \"...\",\n" )
              wxT( "  \"assumptions\": [\"...\"],\n" )
              wxT( "  \"changes\": [\n" )
              wxT( "    {\n" )
              wxT( "      \"change_type\": \"set_value_group\",\n" )
              wxT( "      \"group_id\": 1,\n" )
              wxT( "      \"to_value\": \"4.7k\",\n" )
              wxT( "      \"reason\": \"Consolidate to standard E-series\"\n" )
              wxT( "    }\n" )
              wxT( "  ],\n" )
              wxT( "  \"notes\": \"...\"\n" )
              wxT( "}\n\n" )
              wxT( "Rules:\n" )
              wxT( "- Use the provided group_id values exactly.\n" )
              wxT( "- Only emit changes you are confident about.\n" )
              wxT( "- If no changes are recommended, return an empty changes array.\n" );

    // Text only, for the reasons given at the other call site: the drawing adds nothing
    // to a parts-list question, costs about half the prompt, and is the one input a
    // fixed seed cannot stabilise.
    AI_RESPONSE response = provider->Query( prompt );

    if( response.success )
        return response.text;
    else
        return wxString::Format( wxT( "Error from %s:\n%s" ), provider->GetName(), response.error );
}

void DIALOG_BOM_OPTIMIZER::OnAnalyzeClick( wxCommandEvent& aEvent )
{
    BOM_NEON_BUTTON* analyzeBtn = dynamic_cast<BOM_NEON_BUTTON*>( m_analyzeBtn );

    if( m_queryInProgress )
    {
        // Soft-cancel: we cannot abort the HTTP call, but we ignore its result.
        m_requestToken++;
        m_queryInProgress = false;

        if( analyzeBtn )
        {
            analyzeBtn->SetLabel( wxT( ">> ANALYZE BOM <<" ) );
            analyzeBtn->SetEnabled( true );
        }

        m_statusLabel->SetLabel( wxT( ">> CANCELED" ) );
        m_statusIndicator->SetStatus( AI_STATUS_INDICATOR::WARNING, wxT( "CANCELED" ) );
        m_progressBarNew->SetIndeterminate( false );
        m_progressBarNew->SetProgress( 0 );
        if( m_aiProviderPanel )
            m_aiProviderPanel->SetControlsEnabled( true );
        if( m_aiContextPanel )
            m_aiContextPanel->SetControlsEnabled( true );
        if( m_chkConsolidate ) m_chkConsolidate->Enable( true );
        if( m_chkCostOptimize ) m_chkCostOptimize->Enable( true );
        if( m_chkAvailability ) m_chkAvailability->Enable( true );
        if( m_chkObsolete ) m_chkObsolete->Enable( true );

        m_progressGauge->SetValue( 0 );
        return;
    }

    AI_PROVIDER_MANAGER& mgr = AI_PROVIDER_MANAGER::Instance();
    auto provider = mgr.GetCurrentProvider();

    if( !provider )
    {
        m_statusIndicator->SetStatus( AI_STATUS_INDICATOR::ERROR_STATUS, wxT( "NO PROVIDER" ) );
        m_suggestionsOutput->SetValue( wxT( "Error: No AI provider configured.\n\nPlease configure an AI provider in Tools > AI Assistant." ) );
        return;
    }

    if( !provider->IsConfigured() )
    {
        m_statusIndicator->SetStatus( AI_STATUS_INDICATOR::ERROR_STATUS, wxT( "NOT CONFIGURED" ) );
        m_suggestionsOutput->SetValue( wxString::Format( wxT( "Error: %s is not configured.\n\nPlease set your API key in Tools > AI Assistant > CONFIG." ),
                                                         provider->GetName() ) );
        return;
    }

    if( m_aiProviderPanel )
        m_aiProviderPanel->SetControlsEnabled( false );
    if( m_aiContextPanel )
        m_aiContextPanel->SetControlsEnabled( false );
    if( m_chkConsolidate ) m_chkConsolidate->Enable( false );
    if( m_chkCostOptimize ) m_chkCostOptimize->Enable( false );
    if( m_chkAvailability ) m_chkAvailability->Enable( false );
    if( m_chkObsolete ) m_chkObsolete->Enable( false );

    m_lastBomChanges.clear();
    m_lastBomGroups.clear();
    m_changesList->Clear();
    m_applyBtn->Enable( false );

    m_suggestionsOutput->SetValue( wxT( ">> EXTRACTING BOM DATA...\n" ) );
    m_progressGauge->SetValue( 20 );
    m_statusIndicator->SetStatus( AI_STATUS_INDICATOR::WORKING, wxT( "ANALYZING" ) );
    m_progressBarNew->SetIndeterminate( true );

    if( analyzeBtn )
    {
        analyzeBtn->SetLabel( wxT( "CANCEL" ) );
        analyzeBtn->SetEnabled( true );
    }

    m_queryInProgress = true;
    std::uint64_t token = ++m_requestToken;
    std::shared_ptr<std::atomic<bool>> alive = m_alive;

    wxYield();

    if( token != m_requestToken.load() )
        return; // canceled/superseded before starting

    wxString bomData = ExtractBOMData();
    PopulateBOMList();

    // Build prompt (main thread)
    wxString prompt = AI_CONTEXT::GroundingRules() + wxT( "You are an expert electronics engineer reviewing a bill of materials.\n\n" )
                      wxT( "WHAT YOU HAVE: reference designators, values, footprints and "
                           "quantities taken from the schematic.\n" )
                      wxT( "WHAT YOU DO NOT HAVE: prices, stock levels, lead times or "
                           "lifecycle status. Never state a price, a stock figure or a "
                           "lifecycle status as fact, and never invent a manufacturer part "
                           "number.\n\n" )
                      wxT( "Your goal is to REDUCE THE NUMBER OF DISTINCT LINE ITEMS "
                           "without changing how the circuit behaves.\n\n" );

    prompt += bomData;

    prompt += wxT( "\n\nProvide analysis for the following:\n" );

    if( m_chkConsolidate->IsChecked() )
    {
        prompt += wxT( "\n1. CONSOLIDATION - work from what the data shows:\n" )
                  wxT( "   - Exact duplicates: the same value in the same footprint under "
                       "several references is ALREADY one line item. Say so; do not count "
                       "it as a saving.\n" )
                  wxT( "   - Near values: values close enough that one standard E-series "
                       "value serves all, e.g. 4.7k/4.99k/5.1k -> 4.7k. Name the affected "
                       "references and give the resulting deviation as a percentage.\n" )
                  wxT( "   - Package fragmentation: one value carried in several "
                       "footprints. Unifying the package removes a line item and a reel.\n" )
                  wxT( "   - Capacitors: prefer one dielectric and one voltage rating, "
                       "rounded UP, over several ratings of the same capacitance.\n" )
                  wxT( "   - Resistors: standardise tolerance and power rating upward "
                       "where the schematic does not demand tighter.\n" )
                  wxT( "   - State the distinct line-item count before and after.\n" )
                  wxT( "   - Say explicitly where consolidating would be WRONG: a timing, "
                       "divider, filter or current-sense value is deliberate and must be "
                       "left alone. If you cannot tell whether a value is deliberate, say "
                       "that rather than merging it.\n" );
    }

    if( m_chkCostOptimize->IsChecked() )
    {
        prompt += wxT( "\n2. COST STRUCTURE - you have no pricing data, so reason structurally:\n" )
                  wxT( "   - Fewer distinct line items is the dominant lever at low "
                       "volume; setup and handling per line usually exceeds the part "
                       "cost.\n" )
                  wxT( "   - Flag component classes that are typically expensive here "
                       "(precision or low-tolerance parts, exotic dielectrics, unusual "
                       "packages) and say why, without quoting a price.\n" )
                  wxT( "   - Flag any value that looks non-preferred, since off-E-series "
                       "values usually cost more and stock worse.\n" );
    }

    if( m_chkAvailability->IsChecked() )
    {
        prompt += wxT( "\n3. SOURCING RISK - from the data only, not from stock you cannot see:\n" )
                  wxT( "   - Flag parts specified so tightly that few alternates would "
                       "fit, and say which attribute causes it.\n" )
                  wxT( "   - Flag unusual or legacy packages that narrow the supplier "
                       "field.\n" )
                  wxT( "   - Where a looser but still adequate specification would widen "
                       "the choice, say so and name the references.\n" );
    }

    if( m_chkObsolete->IsChecked() )
    {
        prompt += wxT( "\n4. OBSOLESCENCE CHECK:\n" )
                  wxT( "   - Identify any components that may be obsolete or end-of-life\n" )
                  wxT( "   - Suggest modern replacements\n" )
                  wxT( "   - Note any NRND (Not Recommended for New Designs) parts\n" );
    }

    prompt += wxT( "\n\nReturn your response as JSON only (no Markdown, no code fences). " )
              wxT( "Use this schema:\n\n" )
              wxT( "{\n" )
              wxT( "  \"summary\": \"...\",\n" )
              wxT( "  \"assumptions\": [\"...\"],\n" )
              wxT( "  \"changes\": [\n" )
              wxT( "    {\n" )
              wxT( "      \"change_type\": \"set_value_group\",\n" )
              wxT( "      \"group_id\": 1,\n" )
              wxT( "      \"to_value\": \"4.7k\",\n" )
              wxT( "      \"reason\": \"Consolidate to standard E-series\"\n" )
              wxT( "    }\n" )
              wxT( "  ],\n" )
              wxT( "  \"notes\": \"...\"\n" )
              wxT( "}\n\n" )
              wxT( "Rules:\n" )
              wxT( "- Use the provided group_id values exactly.\n" )
              wxT( "- Only emit changes you are confident about.\n" )
              wxT( "- If no changes are recommended, return an empty changes array.\n" );

    // No schematic image for a BOM review, deliberately.
    //
    // Consolidating a parts list is a question about values, footprints and quantities -
    // all of which are in the text above, none of which the drawing adds to. The picture
    // was costing roughly half the prompt (4676 prompt tokens for 6904 characters of
    // text) and buying nothing.
    //
    // It also made the analysis unrepeatable. The request is seeded so the same board
    // gives the same answer, but a seed only pins the sampler - it cannot help if the
    // input differs, and a freshly rendered bitmap is not guaranteed identical between
    // runs. The same 6904-character prompt was measured returning 149 tokens on one run
    // and exhausting all 24576 on the next.
    const wxString imageBase64;

    m_suggestionsOutput->SetValue( wxT( ">> ANALYZING WITH AI...\n\n[PROCESSING - PLEASE WAIT]\n" ) );
    m_progressGauge->SetValue( 50 );
    m_statusLabel->SetLabel( wxT( "Querying AI provider..." ) );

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

            BOM_NEON_BUTTON* analyzeBtn2 = dynamic_cast<BOM_NEON_BUTTON*>( m_analyzeBtn );
            if( analyzeBtn2 )
            {
                analyzeBtn2->SetLabel( wxT( ">> ANALYZE BOM <<" ) );
                analyzeBtn2->SetEnabled( true );
            }

            if( m_aiProviderPanel )
                m_aiProviderPanel->SetControlsEnabled( true );
            if( m_aiContextPanel )
                m_aiContextPanel->SetControlsEnabled( true );
            if( m_chkConsolidate ) m_chkConsolidate->Enable( true );
            if( m_chkCostOptimize ) m_chkCostOptimize->Enable( true );
            if( m_chkAvailability ) m_chkAvailability->Enable( true );
            if( m_chkObsolete ) m_chkObsolete->Enable( true );

            bool parsedOk = UpdateChangesFromAIResult( result );

            m_progressGauge->SetValue( 100 );

            if( parsedOk )
            {
                m_statusLabel->SetLabel( wxT( "Analysis complete" ) );
                m_statusIndicator->SetStatus( AI_STATUS_INDICATOR::SUCCESS, wxT( "COMPLETE" ) );
                m_progressBarNew->SetIndeterminate( false );
                m_progressBarNew->SetProgress( 100 );
            }
            else
            {
                m_statusLabel->SetLabel( wxT( "Analysis failed" ) );
                m_statusIndicator->SetStatus( AI_STATUS_INDICATOR::ERROR_STATUS, wxT( "FAILED" ) );
                m_progressBarNew->SetIndeterminate( false );
                m_progressBarNew->SetProgress( 0 );
            }
        } );
    } ).detach();
}

bool DIALOG_BOM_OPTIMIZER::UpdateChangesFromAIResult( const wxString& aResultText )
{
    m_lastBomChanges.clear();
    m_changesList->Clear();

    json parsed;
    wxString parseError;

    if( !extractFirstJsonObject( aResultText, parsed, parseError ) )
    {
        // Fallback: show raw provider response.
        wxString out;
        out += wxT( "ERROR: Provider did not return valid JSON.\n" );
        out += parseError + wxT( "\n\n" );
        out += wxT( "RAW RESPONSE:\n" );
        out += wxT( "-------------\n" );
        out += aResultText;
        m_suggestionsOutput->SetValue( out );
        m_applyBtn->Enable( false );
        return false;
    }

    wxString summary;
    if( parsed.contains( "summary" ) && parsed["summary"].is_string() )
        summary = wxString::FromUTF8( parsed["summary"].get<std::string>().c_str() );

    wxString notes;
    if( parsed.contains( "notes" ) && parsed["notes"].is_string() )
        notes = wxString::FromUTF8( parsed["notes"].get<std::string>().c_str() );

    if( parsed.contains( "changes" ) && parsed["changes"].is_array() )
    {
        for( const json& c : parsed["changes"] )
        {
            if( !c.is_object() )
                continue;

            BOM_CHANGE change;

            if( c.contains( "change_type" ) && c["change_type"].is_string() )
                change.changeType = wxString::FromUTF8( c["change_type"].get<std::string>().c_str() );

            if( c.contains( "group_id" ) && c["group_id"].is_number_integer() )
                change.groupId = c["group_id"].get<int>();

            if( c.contains( "to_value" ) && c["to_value"].is_string() )
                change.toValue = wxString::FromUTF8( c["to_value"].get<std::string>().c_str() );

            if( c.contains( "reason" ) && c["reason"].is_string() )
                change.reason = wxString::FromUTF8( c["reason"].get<std::string>().c_str() );

            if( change.groupId <= 0 || change.toValue.IsEmpty() )
                continue;

            if( change.changeType.IsEmpty() )
                change.changeType = wxT( "set_value_group" );

            if( change.changeType != wxT( "set_value_group" ) )
                continue;

            auto grpIt = std::find_if( m_lastBomGroups.begin(), m_lastBomGroups.end(),
                                      [&]( const BOM_GROUP& g ) { return g.id == change.groupId; } );

            if( grpIt == m_lastBomGroups.end() )
                continue;

            // Drop changes that change nothing. Asked to consolidate values, the model
            // readily proposes a group's existing value back to it - "Group 1: 4.7k ->
            // 4.7k, consolidate to standard E-series" - and every such row arrives
            // pre-checked, so applying would rewrite fields to identical text and mark
            // the schematic modified without altering a single part.
            wxString fromValue = grpIt->value;
            wxString toValue = change.toValue;
            fromValue.Trim( true ).Trim( false );
            toValue.Trim( true ).Trim( false );

            if( fromValue.IsSameAs( toValue, false ) )
                continue;

            wxString displayReason = change.reason;
            displayReason.Trim( true ).Trim( false );
            if( displayReason.Length() > 120 )
                displayReason = displayReason.Left( 120 ) + wxT( "..." );

            wxString line = wxString::Format( wxT( "Group %d (qty %d): %s -> %s" ),
                                              grpIt->id, grpIt->qty, grpIt->value, change.toValue );
            if( !displayReason.IsEmpty() )
                line += wxT( "  |  " ) + displayReason;

            m_lastBomChanges.push_back( change );
            m_changesList->Append( line );
            m_changesList->Check( m_changesList->GetCount() - 1, true );
        }
    }

    wxString output;
    if( !summary.IsEmpty() )
    {
        output += wxT( "SUMMARY:\n" );
        output += summary + wxT( "\n\n" );
    }

    output += wxT( "PROPOSED CHANGES:\n" );
    if( m_lastBomChanges.empty() )
    {
        output += wxT( "(none)\n" );
    }
    else
    {
        for( unsigned i = 0; i < m_changesList->GetCount(); i++ )
        {
            output += wxString::Format( wxT( "- %s\n" ), m_changesList->GetString( i ) );
        }
    }

    if( parsed.contains( "assumptions" ) && parsed["assumptions"].is_array() )
    {
        output += wxT( "\nASSUMPTIONS:\n" );
        for( const json& a : parsed["assumptions"] )
        {
            if( a.is_string() )
                output += wxString::Format( wxT( "- %s\n" ), wxString::FromUTF8( a.get<std::string>().c_str() ) );
        }
    }

    if( !notes.IsEmpty() )
    {
        output += wxT( "\nNOTES:\n" );
        output += notes + wxT( "\n" );
    }

    m_suggestionsOutput->SetValue( output );

    m_applyBtn->Enable( !m_lastBomChanges.empty() );
    return true;
}

void DIALOG_BOM_OPTIMIZER::ApplySuggestions()
{
    if( !m_parent )
        return;

    if( m_lastBomChanges.empty() || m_changesList->GetCount() == 0 )
    {
        wxMessageBox( wxT( "No proposed changes to apply. Run analysis first." ),
                      wxT( "Apply Suggestions" ), wxOK | wxICON_INFORMATION, this );
        return;
    }

    std::vector<BOM_CHANGE> selectedChanges;
    std::set<int>           seenGroupIds;
    wxString                warnings;

    size_t count = std::min( m_lastBomChanges.size(), static_cast<size_t>( m_changesList->GetCount() ) );
    for( size_t i = 0; i < count; i++ )
    {
        if( !m_changesList->IsChecked( static_cast<unsigned>( i ) ) )
            continue;

        const BOM_CHANGE& c = m_lastBomChanges[i];

        if( c.groupId <= 0 || c.toValue.IsEmpty() )
            continue;

        if( seenGroupIds.count( c.groupId ) )
        {
            warnings += wxString::Format( wxT( "- Duplicate change for group %d ignored.\n" ), c.groupId );
            continue;
        }

        selectedChanges.push_back( c );
        seenGroupIds.insert( c.groupId );
    }

    if( selectedChanges.empty() )
    {
        wxMessageBox( wxT( "No checked changes to apply." ),
                      wxT( "Apply Suggestions" ), wxOK | wxICON_INFORMATION, this );
        return;
    }

    struct SYMBOL_ENTRY
    {
        SCH_SYMBOL* symbol = nullptr;
        SCH_SCREEN* screen = nullptr;
    };

    std::map<wxString, std::vector<SYMBOL_ENTRY>> symbolsByKey;
    AI_CONTEXT::SCOPE                             scope = m_lastAnalysisScope;
    SCHEMATIC&                                    schematic = m_parent->Schematic();

    auto addSymbol = [&]( SCH_SYMBOL* symbol, SCH_SCREEN* screen, const SCH_SHEET_PATH* sheet )
    {
        if( !symbol || !screen )
            return;

        if( symbol->GetLibId().GetLibNickname().wx_str().Contains( wxT( "power" ) ) )
            return;

        const SCH_SHEET_PATH* sp = sheet ? sheet : &m_parent->GetCurrentSheet();

        wxString value = symbol->GetValue( true, sp, false );
        wxString footprint = symbol->GetFootprintFieldText( true, sp, false );
        wxString lib = symbol->GetLibId().GetLibItemName().wx_str();

        wxString key = value + wxT( "|" ) + footprint + wxT( "|" ) + lib;
        symbolsByKey[key].push_back( { symbol, screen } );
    };

    if( scope == AI_CONTEXT::SCOPE::SELECTION )
    {
        SCH_SCREEN* screen = m_parent->GetScreen();
        if( screen )
        {
            SELECTION& selection = m_parent->GetCurrentSelection();
            for( EDA_ITEM* item : selection )
            {
                if( SCH_SYMBOL* symbol = dynamic_cast<SCH_SYMBOL*>( item ) )
                    addSymbol( symbol, screen, nullptr );
            }
        }
    }
    else if( scope == AI_CONTEXT::SCOPE::CURRENT_SHEET )
    {
        SCH_SCREEN* screen = m_parent->GetScreen();
        if( screen )
        {
            for( SCH_ITEM* item : screen->Items().OfType( SCH_SYMBOL_T ) )
                addSymbol( static_cast<SCH_SYMBOL*>( item ), screen, nullptr );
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
                addSymbol( static_cast<SCH_SYMBOL*>( item ), sheetScreen, &sheet );
        }
    }

    auto scopeName = [&]() -> wxString
    {
        switch( scope )
        {
        case AI_CONTEXT::SCOPE::SELECTION:     return wxT( "Selection" );
        case AI_CONTEXT::SCOPE::CURRENT_SHEET: return wxT( "Current Sheet" );
        case AI_CONTEXT::SCOPE::HIERARCHY:     return wxT( "Hierarchy" );
        case AI_CONTEXT::SCOPE::WHOLE_PROJECT: return wxT( "Whole Project" );
        default:                               return wxT( "Unknown" );
        }
    };

    int totalMatchedSymbols = 0;
    wxString details;

    for( const BOM_CHANGE& c : selectedChanges )
    {
        auto grpIt = std::find_if( m_lastBomGroups.begin(), m_lastBomGroups.end(),
                                  [&]( const BOM_GROUP& g ) { return g.id == c.groupId; } );

        if( grpIt == m_lastBomGroups.end() )
            continue;

        int matches = 0;
        auto it = symbolsByKey.find( grpIt->key );
        if( it != symbolsByKey.end() )
            matches = static_cast<int>( it->second.size() );

        totalMatchedSymbols += matches;

        details += wxString::Format( wxT( "- Group %d: %s -> %s  (matches: %d)\n" ),
                                     grpIt->id, grpIt->value, c.toValue, matches );
    }

    if( totalMatchedSymbols == 0 )
    {
        wxMessageBox( wxT( "None of the selected changes match any symbols in the current scope.\n\n" )
                      wxT( "Tip: The schematic may have changed since analysis. Re-run Analyze." ),
                      wxT( "Apply Suggestions" ), wxOK | wxICON_INFORMATION, this );
        return;
    }

    wxString msg;
    msg += wxString::Format( wxT( "Scope: %s\n" ), scopeName() );
    msg += wxString::Format( wxT( "Changes: %zu\n" ), selectedChanges.size() );
    msg += wxString::Format( wxT( "Symbols to update (matched): %d\n\n" ), totalMatchedSymbols );
    msg += wxT( "DETAILS:\n" );
    msg += details;

    if( wxMessageBox( msg, wxT( "Apply AI Suggestions" ),
                      wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this ) != wxYES )
    {
        return;
    }

    m_progressGauge->SetValue( 20 );
    m_statusLabel->SetLabel( wxT( "Applying changes..." ) );
    m_statusIndicator->SetStatus( AI_STATUS_INDICATOR::WORKING, wxT( "APPLYING" ) );
    m_progressBarNew->SetIndeterminate( true );
    wxYield();

    SCH_COMMIT commit( m_parent );

    int appliedGroups = 0;
    int appliedSymbols = 0;
    int groupsWithNoMatches = 0;

    for( const BOM_CHANGE& c : selectedChanges )
    {
        auto grpIt = std::find_if( m_lastBomGroups.begin(), m_lastBomGroups.end(),
                                  [&]( const BOM_GROUP& g ) { return g.id == c.groupId; } );

        if( grpIt == m_lastBomGroups.end() )
            continue;

        auto it = symbolsByKey.find( grpIt->key );
        if( it == symbolsByKey.end() || it->second.empty() )
        {
            groupsWithNoMatches++;
            continue;
        }

        appliedGroups++;

        for( const SYMBOL_ENTRY& e : it->second )
        {
            if( !e.symbol || !e.screen )
                continue;

            commit.Modify( e.symbol, e.screen );
            e.symbol->SetValueFieldText( c.toValue );
            appliedSymbols++;
        }
    }

    if( appliedSymbols > 0 )
    {
        m_parent->SyncView();
        commit.Push( wxT( "AI BOM Optimizer: Apply suggestions" ) );
    }

    m_progressBarNew->SetIndeterminate( false );
    m_progressBarNew->SetProgress( 100 );
    m_progressGauge->SetValue( 100 );
    m_statusIndicator->SetStatus( AI_STATUS_INDICATOR::SUCCESS, wxT( "DONE" ) );

    m_lastBomChanges.clear();
    m_changesList->Clear();
    m_applyBtn->Enable( false );

    // Refresh BOM list (values may have changed).
    m_lastBomGroups.clear();
    PopulateBOMList();

    wxString appliedSummary;
    appliedSummary += wxT( "\n\nAPPLIED:\n" );
    appliedSummary += wxString::Format( wxT( "- Groups applied: %d\n" ), appliedGroups );
    appliedSummary += wxString::Format( wxT( "- Symbols updated: %d\n" ), appliedSymbols );
    if( groupsWithNoMatches > 0 )
        appliedSummary += wxString::Format( wxT( "- Groups with no matches: %d\n" ), groupsWithNoMatches );
    if( !warnings.IsEmpty() )
    {
        appliedSummary += wxT( "\nWARNINGS:\n" );
        appliedSummary += warnings;
    }

    m_suggestionsOutput->SetValue( m_suggestionsOutput->GetValue() + appliedSummary );
    m_statusLabel->SetLabel( wxString::Format( wxT( "Applied %d changes to %d symbols" ),
                                              appliedGroups, appliedSymbols ) );
}

void DIALOG_BOM_OPTIMIZER::OnExportClick( wxCommandEvent& aEvent )
{
    wxString content = m_suggestionsOutput->GetValue();
    if( content.IsEmpty() )
    {
        wxMessageBox( wxT( "No analysis to export. Run analysis first." ),
                      wxT( "Export" ), wxOK | wxICON_INFORMATION, this );
        return;
    }

    wxFileDialog dlg( this, wxT( "Export BOM Analysis" ), wxEmptyString, wxT( "bom_analysis.txt" ),
                      wxT( "Text files (*.txt)|*.txt|Markdown files (*.md)|*.md|All files (*.*)|*.*" ),
                      wxFD_SAVE | wxFD_OVERWRITE_PROMPT );

    if( dlg.ShowModal() == wxID_OK )
    {
        wxString filename = dlg.GetPath();
        wxFFileOutputStream output( filename );
        if( output.IsOk() )
        {
            wxString bomData = ExtractBOMData();
            wxString fullContent = bomData + wxT( "\n\n" ) + wxT( "AI ANALYSIS:\n" ) +
                                   wxT( "============\n\n" ) + content;
            output.Write( fullContent.utf8_str(), fullContent.Len() );
            m_statusLabel->SetLabel( wxT( "Exported to: " ) + filename );
        }
    }
}

void DIALOG_BOM_OPTIMIZER::OnApplyClick( wxCommandEvent& aEvent )
{
    ApplySuggestions();
}

void DIALOG_BOM_OPTIMIZER::OnCloseClick( wxCommandEvent& aEvent )
{
    EndModal( wxID_CLOSE );
}
