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

#include <widgets/synthwave_theme.h>

#include <wx/aui/aui.h>
#include <wx/propgrid/propgrid.h>
#include <wx/window.h>

namespace SYNTHWAVE
{

static bool s_enabled = true;

bool IsEnabled()
{
    return s_enabled;
}


void SetEnabled( bool aEnable )
{
    s_enabled = aEnable;
}


const wxColour& BgDark()    { static const wxColour c(  13,   2,  33 ); return c; }
const wxColour& BgPanel()   { static const wxColour c(  20,   5,  45 ); return c; }
const wxColour& Cyan()      { static const wxColour c(   0, 255, 255 ); return c; }
const wxColour& Pink()      { static const wxColour c( 255,  41, 117 ); return c; }
const wxColour& Purple()    { static const wxColour c( 157,  78, 221 ); return c; }
const wxColour& Yellow()    { static const wxColour c( 255, 230, 109 ); return c; }
const wxColour& CaptionBg() { static const wxColour c(  30,  10,  60 ); return c; }
const wxColour& SelectBg()  { static const wxColour c(  60,  20, 100 ); return c; }


void ApplyToWindowTree( wxWindow* aWindow )
{
    if( !aWindow )
        return;

    aWindow->SetBackgroundColour( BgPanel() );
    aWindow->SetForegroundColour( Cyan() );

    for( wxWindow* child : aWindow->GetChildren() )
        ApplyToWindowTree( child );
}


void ApplyToPropertyGrid( wxPropertyGrid* aGrid )
{
    if( !aGrid )
        return;

    aGrid->SetBackgroundColour( BgPanel() );
    aGrid->SetForegroundColour( Cyan() );
    aGrid->SetCaptionBackgroundColour( CaptionBg() );
    aGrid->SetCaptionTextColour( Pink() );
    aGrid->SetCellBackgroundColour( BgPanel() );
    aGrid->SetCellTextColour( Cyan() );
    aGrid->SetLineColour( Purple() );
    aGrid->SetMarginColour( wxColour( 25, 8, 50 ) );
    aGrid->SetSelectionBackgroundColour( SelectBg() );
    aGrid->SetSelectionTextColour( Yellow() );
    aGrid->SetEmptySpaceColour( BgPanel() );
    aGrid->Refresh();
}


void ApplyToAuiManager( wxAuiManager& aAuiMgr )
{
    wxAuiDockArt* art = aAuiMgr.GetArtProvider();

    if( !art )
        return;

    art->SetColour( wxAUI_DOCKART_BACKGROUND_COLOUR, BgDark() );
    art->SetColour( wxAUI_DOCKART_SASH_COLOUR, Purple() );
    art->SetColour( wxAUI_DOCKART_ACTIVE_CAPTION_COLOUR, SelectBg() );
    art->SetColour( wxAUI_DOCKART_ACTIVE_CAPTION_GRADIENT_COLOUR, BgDark() );
    art->SetColour( wxAUI_DOCKART_ACTIVE_CAPTION_TEXT_COLOUR, Pink() );
    art->SetColour( wxAUI_DOCKART_INACTIVE_CAPTION_COLOUR, CaptionBg() );
    art->SetColour( wxAUI_DOCKART_INACTIVE_CAPTION_GRADIENT_COLOUR, BgDark() );
    art->SetColour( wxAUI_DOCKART_INACTIVE_CAPTION_TEXT_COLOUR, Cyan() );
    art->SetColour( wxAUI_DOCKART_BORDER_COLOUR, Purple() );
    art->SetColour( wxAUI_DOCKART_GRIPPER_COLOUR, Purple() );
}


void ApplyToFrame( wxWindow* aFrame,
                   wxAuiManager& aAuiMgr,
                   const std::vector<wxWindow*>& aPanels,
                   const std::vector<wxWindow*>& aToolbars,
                   wxWindow* aMessagePanel,
                   wxPropertyGrid* aPropertyGrid )
{
    if( !s_enabled )
        return;

    if( aFrame )
        aFrame->SetBackgroundColour( BgDark() );

    for( wxWindow* panel : aPanels )
        ApplyToWindowTree( panel );

    ApplyToPropertyGrid( aPropertyGrid );

    for( wxWindow* toolbar : aToolbars )
    {
        if( !toolbar )
            continue;

        toolbar->SetBackgroundColour( BgDark() );
        toolbar->Refresh();
    }

    if( aMessagePanel )
    {
        aMessagePanel->SetBackgroundColour( BgDark() );
        aMessagePanel->SetForegroundColour( Cyan() );
        aMessagePanel->Refresh();
    }

    ApplyToAuiManager( aAuiMgr );
}

} // namespace SYNTHWAVE
