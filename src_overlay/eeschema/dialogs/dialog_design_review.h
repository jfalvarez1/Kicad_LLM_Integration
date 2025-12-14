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

#ifndef DIALOG_DESIGN_REVIEW_H
#define DIALOG_DESIGN_REVIEW_H

#include <dialog_shim.h>
#include <wx/treectrl.h>
#include <wx/choice.h>
#include <wx/textctrl.h>
#include <wx/gauge.h>
#include <wx/stattext.h>
#include <wx/button.h>
#include <wx/timer.h>
#include <atomic>
#include <cstdint>
#include <memory>
#include <wx/checkbox.h>
#include <dialogs/ai_ui_components.h>

class SCH_EDIT_FRAME;
class REV_SYNTH_LABEL;
class PANEL_AI_PROVIDER;
class PANEL_AI_CONTEXT;

/**
 * Design Review Checklist dialog - AI-powered design review and verification
 *
 * Features:
 * - Circuit type identification
 * - Auto-generated checklist based on circuit type
 * - AI-powered issue detection
 * - Exportable review report
 * - Manual check items for engineer review
 */
class DIALOG_DESIGN_REVIEW : public DIALOG_SHIM
{
public:
    DIALOG_DESIGN_REVIEW( SCH_EDIT_FRAME* aParent );
    ~DIALOG_DESIGN_REVIEW();

private:
    void OnGenerateClick( wxCommandEvent& aEvent );
    void OnExportClick( wxCommandEvent& aEvent );
    void OnCloseClick( wxCommandEvent& aEvent );
    void OnAnimTimer( wxTimerEvent& aEvent );
    void OnChecklistItemToggle( wxTreeEvent& aEvent );

    wxString ExtractSchematicContext();
    wxString GenerateChecklist();
    wxString CaptureSchematicImage();

    bool PopulateChecklist( const wxString& aAIResponse );

private:
    SCH_EDIT_FRAME*  m_parent;

    // UI Elements
    wxStaticText*    m_titleLabel;
    wxChoice*        m_circuitType;
    wxTreeCtrl*      m_checklistTree;
    wxPanel*         m_generateBtn;
    wxTextCtrl*      m_issuesOutput;
    wxPanel*         m_exportBtn;
    wxPanel*         m_closeBtn;
    wxGauge*         m_progressGauge;
    REV_SYNTH_LABEL* m_statusLabel;
    REV_SYNTH_LABEL* m_scoreLabel;
    wxPanel*         m_mainPanel;

    // Shared panels
    PANEL_AI_PROVIDER* m_aiProviderPanel;
    PANEL_AI_CONTEXT*  m_aiContextPanel;

    // Animation
    wxTimer*         m_animTimer;
    float            m_animPhase;

    // Improved UI components
    AI_STATUS_INDICATOR* m_statusIndicator;
    AI_PROGRESS_BAR*     m_progressBarNew;

    // Async request control
    std::shared_ptr<std::atomic<bool>> m_alive;
    std::atomic<std::uint64_t>         m_requestToken;
    bool                               m_queryInProgress;
};

#endif // DIALOG_DESIGN_REVIEW_H
