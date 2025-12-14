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

#ifndef DIALOG_BOM_OPTIMIZER_H
#define DIALOG_BOM_OPTIMIZER_H

#include <dialog_shim.h>
#include <wx/listctrl.h>
#include <wx/choice.h>
#include <wx/checkbox.h>
#include <wx/textctrl.h>
#include <wx/gauge.h>
#include <wx/stattext.h>
#include <wx/button.h>
#include <wx/timer.h>
#include <atomic>
#include <cstdint>
#include <memory>
#include <wx/checklst.h>
#include <ai/ai_context.h>
#include <vector>
#include <dialogs/ai_ui_components.h>

class SCH_EDIT_FRAME;
class PANEL_AI_PROVIDER;
class PANEL_AI_CONTEXT;

/**
 * BOM Optimizer dialog - AI-powered Bill of Materials analysis and optimization
 *
 * Features:
 * - Value consolidation (suggest standard values)
 * - Cost optimization (find cheaper alternatives)
 * - Availability analysis (identify hard-to-source parts)
 * - Multi-source risk identification
 * - Obsolete part warnings
 */
class DIALOG_BOM_OPTIMIZER : public DIALOG_SHIM
{
public:
    DIALOG_BOM_OPTIMIZER( SCH_EDIT_FRAME* aParent );
    ~DIALOG_BOM_OPTIMIZER();

private:
    void OnAnalyzeClick( wxCommandEvent& aEvent );
    void OnExportClick( wxCommandEvent& aEvent );
    void OnApplyClick( wxCommandEvent& aEvent );
    void OnCloseClick( wxCommandEvent& aEvent );
    void OnOptimizationTypeChange( wxCommandEvent& aEvent );
    void OnAnimTimer( wxTimerEvent& aEvent );

    wxString ExtractBOMData();
    wxString AnalyzeBOM( const wxString& aBomData, const wxString& aOptType );
    wxString CaptureSchematicImage();

    void PopulateBOMList();
    bool UpdateChangesFromAIResult( const wxString& aResultText );
    void ApplySuggestions();

private:
    struct BOM_GROUP
    {
        int      id = 0;
        wxString key;
        wxString exampleRef;
        wxString value;
        wxString footprint;
        wxString lib;
        int      qty = 0;
    };

    struct BOM_CHANGE
    {
        int      groupId = 0;
        wxString changeType; // e.g. "set_value_group"
        wxString toValue;
        wxString reason;
    };

    SCH_EDIT_FRAME*  m_parent;

    // UI Elements
    wxStaticText*    m_titleLabel;
    wxListCtrl*      m_bomList;
    wxChoice*        m_optimizeType;
    wxCheckBox*      m_chkConsolidate;
    wxCheckBox*      m_chkCostOptimize;
    wxCheckBox*      m_chkAvailability;
    wxCheckBox*      m_chkObsolete;
    wxPanel*         m_analyzeBtn;
    wxTextCtrl*      m_suggestionsOutput;
    wxPanel*         m_exportBtn;
    wxPanel*         m_applyBtn;
    wxPanel*         m_closeBtn;
    wxGauge*         m_progressGauge;
    wxStaticText*    m_statusLabel;
    wxPanel*         m_mainPanel;
    wxCheckListBox*  m_changesList;

    // Shared panels
    PANEL_AI_PROVIDER* m_aiProviderPanel;
    PANEL_AI_CONTEXT*  m_aiContextPanel;

    AI_CONTEXT::SCOPE     m_lastAnalysisScope;
    std::vector<BOM_GROUP>  m_lastBomGroups;
    std::vector<BOM_CHANGE> m_lastBomChanges;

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

#endif // DIALOG_BOM_OPTIMIZER_H
