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

#include <wx/propgrid/property.h>
#include <wx/colour.h>


/**
 * Enhanced renderer to work around some limitations in wxWidgets 3.0 capabilities
 * Now includes Synthwave dark theme support for Windows
 */
class PG_CELL_RENDERER : public wxPGDefaultRenderer
{
public:
    PG_CELL_RENDERER();
    virtual ~PG_CELL_RENDERER() = default;

    bool Render( wxDC &aDC, const wxRect &aRect, const wxPropertyGrid *aGrid,
                 wxPGProperty *aProperty, int aColumn, int aItem, int aFlags ) const override;

    // Synthwave theme control
    static void EnableSynthwaveTheme( bool aEnable ) { s_synthwaveEnabled = aEnable; }
    static bool IsSynthwaveEnabled() { return s_synthwaveEnabled; }

    // Synthwave color palette
    static const wxColour& GetSynthBgDark()   { static wxColour c( 13, 2, 33 );      return c; }
    static const wxColour& GetSynthBgPanel()  { static wxColour c( 20, 5, 45 );      return c; }
    static const wxColour& GetSynthCyan()     { static wxColour c( 0, 255, 255 );    return c; }
    static const wxColour& GetSynthPink()     { static wxColour c( 255, 41, 117 );   return c; }
    static const wxColour& GetSynthPurple()   { static wxColour c( 157, 78, 221 );   return c; }
    static const wxColour& GetSynthYellow()   { static wxColour c( 255, 230, 109 );  return c; }
    static const wxColour& GetSynthCaptionBg(){ static wxColour c( 30, 10, 60 );     return c; }
    static const wxColour& GetSynthSelectBg() { static wxColour c( 60, 20, 100 );    return c; }

private:
    static bool s_synthwaveEnabled;
};