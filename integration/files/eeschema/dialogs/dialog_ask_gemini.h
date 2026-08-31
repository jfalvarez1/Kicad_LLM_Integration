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

#ifndef DIALOG_ASK_GEMINI_H
#define DIALOG_ASK_GEMINI_H

#include <dialog_shim.h>
#include <wx/textctrl.h>
#include <wx/button.h>
#include <wx/stattext.h>
#include <wx/sizer.h>
#include <wx/timer.h>
#include <wx/panel.h>
#include <wx/dcbuffer.h>
#include <wx/choice.h>
#include <atomic>
#include <cstdint>
#include <memory>
#include <ai/ai_provider.h>
#include <dialogs/ai_ui_components.h>

class SCH_EDIT_FRAME;
class PANEL_AI_PROVIDER;
class PANEL_AI_CONTEXT;

/**
 * Custom label with TRUE transparency on Windows
 * Uses custom painting to draw text over parent background
 * This works where wxStaticText + wxBG_STYLE_TRANSPARENT fails
 */
class SYNTH_LABEL : public wxWindow
{
public:
    SYNTH_LABEL( wxWindow* aParent, wxWindowID aId, const wxString& aLabel,
                 const wxPoint& aPos = wxDefaultPosition,
                 const wxSize& aSize = wxDefaultSize,
                 long aStyle = 0 );

    void SetLabel( const wxString& aLabel ) override;
    wxString GetLabel() const override { return m_label; }
    bool SetForegroundColour( const wxColour& aColour ) override;
    bool SetFont( const wxFont& aFont ) override;
    wxFont GetFont() const { return m_font; }
    wxSize DoGetBestSize() const override;

private:
    void OnPaint( wxPaintEvent& aEvent );
    void OnEraseBackground( wxEraseEvent& aEvent ) { /* Do nothing - key for transparency */ }

    wxString  m_label;
    wxColour  m_foregroundColour;
    wxFont    m_font;
};

/**
 * Custom panel with synthwave gradient background
 */
class SYNTHWAVE_PANEL : public wxPanel
{
public:
    SYNTHWAVE_PANEL( wxWindow* aParent );
    // Don't refresh the whole panel on phase change - this causes child flicker
    // Only refresh specific regions that need animation
    void SetAnimationPhase( float aPhase ) { m_animPhase = aPhase; /* Skip Refresh() to prevent flicker */ }

private:
    void OnPaint( wxPaintEvent& aEvent );
    void OnEraseBackground( wxEraseEvent& aEvent ) { /* Do nothing to prevent flicker */ }
    float m_animPhase;
};

/**
 * Custom neon-styled button for synthwave theme
 */
class NEON_BUTTON : public wxPanel
{
public:
    NEON_BUTTON( wxWindow* aParent, wxWindowID aId, const wxString& aLabel,
                 const wxColour& aGlowColor = wxColour( 255, 41, 117 ) );

    void SetGlowIntensity( float aIntensity );
    void SetLabel( const wxString& aLabel ) override { m_label = aLabel; Refresh(); }
    wxString GetLabel() const override { return m_label; }
    void SetEnabled( bool aEnabled ) { m_enabled = aEnabled; Refresh(); }

private:
    void OnPaint( wxPaintEvent& aEvent );
    void OnEraseBackground( wxEraseEvent& aEvent ) { }
    void OnMouseEnter( wxMouseEvent& aEvent );
    void OnMouseLeave( wxMouseEvent& aEvent );
    void OnMouseDown( wxMouseEvent& aEvent );
    void OnMouseUp( wxMouseEvent& aEvent );

    wxString  m_label;
    wxColour  m_glowColor;
    float     m_glowIntensity;
    bool      m_hovered;
    bool      m_pressed;
    bool      m_enabled;
};

/**
 * Dialog for querying Google Gemini AI about the schematic
 * Features synthwave/retrowave dark theme with animations
 */
class DIALOG_ASK_GEMINI : public DIALOG_SHIM
{
public:
    DIALOG_ASK_GEMINI( SCH_EDIT_FRAME* aParent );
    ~DIALOG_ASK_GEMINI();

private:
    void OnAskButtonClick( wxCommandEvent& aEvent );
    void OnCloseButtonClick( wxCommandEvent& aEvent );
    void OnQuickQuestion( wxCommandEvent& aEvent );
    void OnAnimationTimer( wxTimerEvent& aEvent );
    void OnNeonButtonClick( wxMouseEvent& aEvent );

    void ApplySynthwaveTheme();
    void UpdateAnimations();

    wxString QueryAI( const wxString& aQuestion, const wxString& aImageBase64 );
    wxString GetSchematicContext();
    wxString CaptureSchematicImage();

    SCH_EDIT_FRAME*   m_parent;
    SYNTHWAVE_PANEL*  m_mainPanel;
    wxTextCtrl*       m_questionInput;
    wxTextCtrl*       m_responseOutput;
    SYNTH_LABEL*      m_titleLabel;
    SYNTH_LABEL*      m_descLabel;
    SYNTH_LABEL*      m_questionLabel;
    SYNTH_LABEL*      m_responseLabel;

    // Neon buttons
    NEON_BUTTON*      m_askButton;
    NEON_BUTTON*      m_closeButton;
    NEON_BUTTON*      m_btnAnalyze;
    NEON_BUTTON*      m_btnSuggest;
    NEON_BUTTON*      m_btnExplain;

    // Shared panels
    PANEL_AI_PROVIDER* m_aiProviderPanel;
    PANEL_AI_CONTEXT*  m_aiContextPanel;

    // New UI components
    AI_STATUS_INDICATOR* m_statusIndicator;
    AI_PROGRESS_BAR*     m_progressBar;

    // Async request control
    std::shared_ptr<std::atomic<bool>> m_alive;
    std::atomic<std::uint64_t>         m_requestToken;
    bool                               m_queryInProgress;

    // Animation
    wxTimer*          m_animTimer;
    float             m_animPhase;
    int               m_scanlinePos;

    // Synthwave color palette
    static const wxColour SYNTH_BG_DARK;
    static const wxColour SYNTH_BG_MID;
    static const wxColour SYNTH_PINK;
    static const wxColour SYNTH_CYAN;
    static const wxColour SYNTH_PURPLE;
    static const wxColour SYNTH_YELLOW;
    static const wxColour SYNTH_TEXT;

};

#endif // DIALOG_ASK_GEMINI_H
