/*
 * Shared AI Context Scope Panel implementation
 */

#include <dialogs/panel_ai_context.h>

PANEL_AI_CONTEXT::PANEL_AI_CONTEXT( wxWindow* aParent, AI_CONTEXT::SCOPE aDefaultScope ) :
        wxPanel( aParent, wxID_ANY ),
        m_scopeChoice( nullptr ),
        m_scopeLabel( nullptr )
{
    // Without this the panel keeps the default light system background and shows up as a
    // white strip across an otherwise dark dialog.
    SetBackgroundColour( AI_COLORS::BG_DARK );

    wxBoxSizer* rowSizer = new wxBoxSizer( wxHORIZONTAL );

    m_scopeLabel = new AI_TRANSPARENT_LABEL( this, wxID_ANY, wxT( "CONTEXT:" ) );
    m_scopeLabel->SetForegroundColour( AI_COLORS::NEON_YELLOW );
    rowSizer->Add( m_scopeLabel, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, AI_SPACING::SM );

    m_scopeChoice = AI_UI::CreateStyledChoice( this, 170 );
    m_scopeChoice->Append( wxT( "Selection" ) );
    m_scopeChoice->Append( wxT( "Current Sheet" ) );
    m_scopeChoice->Append( wxT( "Hierarchy" ) );
    m_scopeChoice->Append( wxT( "Whole Project" ) );

    int defaultSel = 1;
    switch( aDefaultScope )
    {
    case AI_CONTEXT::SCOPE::SELECTION:     defaultSel = 0; break;
    case AI_CONTEXT::SCOPE::CURRENT_SHEET: defaultSel = 1; break;
    case AI_CONTEXT::SCOPE::HIERARCHY:     defaultSel = 2; break;
    case AI_CONTEXT::SCOPE::WHOLE_PROJECT: defaultSel = 3; break;
    }

    m_scopeChoice->SetSelection( defaultSel );
    rowSizer->Add( m_scopeChoice, 0, wxALIGN_CENTER_VERTICAL );

    SetSizerAndFit( rowSizer );
}


AI_CONTEXT::SCOPE PANEL_AI_CONTEXT::GetScope() const
{
    int sel = m_scopeChoice ? m_scopeChoice->GetSelection() : wxNOT_FOUND;

    switch( sel )
    {
    case 0:  return AI_CONTEXT::SCOPE::SELECTION;
    case 1:  return AI_CONTEXT::SCOPE::CURRENT_SHEET;
    case 2:  return AI_CONTEXT::SCOPE::HIERARCHY;
    case 3:  return AI_CONTEXT::SCOPE::WHOLE_PROJECT;
    default: return AI_CONTEXT::SCOPE::CURRENT_SHEET;
    }
}


void PANEL_AI_CONTEXT::SetControlsEnabled( bool enabled )
{
    if( m_scopeChoice )
        m_scopeChoice->Enable( enabled );
}
