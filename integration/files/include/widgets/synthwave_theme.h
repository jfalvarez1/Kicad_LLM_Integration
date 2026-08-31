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

#ifndef SYNTHWAVE_THEME_H
#define SYNTHWAVE_THEME_H

#include <vector>

#include <wx/colour.h>

class wxAuiManager;
class wxPropertyGrid;
class wxWindow;

/**
 * Retro-neon ("synthwave") dark theme shared by the LLM assistant dialogs and the
 * schematic editor chrome.
 *
 * This lives in its own translation unit on purpose: keeping the palette and the
 * window-walking helpers out of KiCad's own sources means the fork only has to patch
 * a handful of call sites, so rebasing onto a new KiCad release stays cheap.
 */
namespace SYNTHWAVE
{

bool IsEnabled();
void SetEnabled( bool aEnable );

const wxColour& BgDark();
const wxColour& BgPanel();
const wxColour& Cyan();
const wxColour& Pink();
const wxColour& Purple();
const wxColour& Yellow();
const wxColour& CaptionBg();
const wxColour& SelectBg();

/**
 * Recursively apply the panel background and foreground to @p aWindow and every child.
 * Safely ignores a null window.
 */
void ApplyToWindowTree( wxWindow* aWindow );

/**
 * Recolour a property grid's cells, captions, margins and selection.
 */
void ApplyToPropertyGrid( wxPropertyGrid* aGrid );

/**
 * Recolour AUI pane captions, sashes, gripper and borders.
 */
void ApplyToAuiManager( wxAuiManager& aAuiMgr );

/**
 * Theme a whole editor frame in one call.
 *
 * Null entries in @p aPanels and @p aToolbars are skipped, so callers can pass members
 * that a given frame does not create.
 *
 * @param aFrame        the frame itself
 * @param aAuiMgr       the frame's AUI manager
 * @param aPanels       docked panes (hierarchy, search, properties, selection filter, ...)
 * @param aToolbars     action toolbars
 * @param aMessagePanel the bottom message panel, may be null
 * @param aPropertyGrid the properties panel's grid, may be null
 */
void ApplyToFrame( wxWindow* aFrame,
                   wxAuiManager& aAuiMgr,
                   const std::vector<wxWindow*>& aPanels,
                   const std::vector<wxWindow*>& aToolbars,
                   wxWindow* aMessagePanel,
                   wxPropertyGrid* aPropertyGrid );

} // namespace SYNTHWAVE

#endif // SYNTHWAVE_THEME_H
