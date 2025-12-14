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

#ifndef SYNTHWAVE_CHECKBOX_H
#define SYNTHWAVE_CHECKBOX_H

#include <wx/panel.h>
#include <wx/timer.h>

/**
 * A custom owner-drawn checkbox with synthwave/neon styling.
 * Uses manual wxDC drawing to bypass Windows native rendering.
 */
class SYNTHWAVE_CHECKBOX : public wxPanel
{
public:
    SYNTHWAVE_CHECKBOX( wxWindow* aParent, wxWindowID aId = wxID_ANY,
                        const wxString& aLabel = wxEmptyString,
                        const wxPoint& aPos = wxDefaultPosition,
                        const wxSize& aSize = wxDefaultSize );

    ~SYNTHWAVE_CHECKBOX();

    void SetValue( bool aValue );
    bool GetValue() const { return m_checked; }

    void SetLabel( const wxString& aLabel ) override;
    wxString GetLabel() const override { return m_label; }

    void SetToolTip( const wxString& aTip );

    // Animation control
    void SetAnimationEnabled( bool aEnabled ) { m_animationEnabled = aEnabled; }

private:
    void OnPaint( wxPaintEvent& aEvent );
    void OnMouse( wxMouseEvent& aEvent );
    void OnTimer( wxTimerEvent& aEvent );
    void OnSize( wxSizeEvent& aEvent );

    bool        m_checked;
    bool        m_hover;
    wxString    m_label;
    float       m_glowPhase;
    bool        m_animationEnabled;
    wxTimer*    m_animTimer;

    // Synthwave colors
    static const wxColour s_bgColor;
    static const wxColour s_borderColor;
    static const wxColour s_checkColor;
    static const wxColour s_hoverColor;
    static const wxColour s_textColor;
    static const wxColour s_glowColor;

    wxDECLARE_EVENT_TABLE();
};

#endif // SYNTHWAVE_CHECKBOX_H
