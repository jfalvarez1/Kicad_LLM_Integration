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

#ifndef DIALOG_POWER_ANALYSIS_H
#define DIALOG_POWER_ANALYSIS_H

#include <dialog_shim.h>
#include <wx/listctrl.h>
#include <wx/choice.h>
#include <wx/textctrl.h>
#include <wx/gauge.h>
#include <wx/stattext.h>
#include <wx/button.h>
#include <wx/timer.h>
#include <atomic>
#include <cstdint>
#include <memory>
#include <map>
#include <wx/treectrl.h>
#include <dialogs/ai_ui_components.h>
#include <ai/power_analyzer.h>

class SCH_EDIT_FRAME;
class PANEL_AI_PROVIDER;
class PANEL_AI_CONTEXT;

/**
 * Power Analysis dialog - AI-powered power distribution and consumption analysis
 *
 * Structure is computed from the schematic's connection graph by POWER_ANALYZER and is
 * exact: which rails exist, what drives each one, what draws from it, and which have no
 * capacitor to ground. The model is asked only to prioritise and explain those findings.
 *
 * It does NOT estimate current or power. It used to, by apportioning an invented total
 * across rails and dividing by a voltage guessed from the rail's name; that produced
 * confident three-decimal figures derived from nothing in the design. Current needs
 * datasheets and an operating point, and a schematic has neither.
 */
class DIALOG_POWER_ANALYSIS : public DIALOG_SHIM
{
public:
    DIALOG_POWER_ANALYSIS( SCH_EDIT_FRAME* aParent );
    ~DIALOG_POWER_ANALYSIS();

private:
    void OnAnalyzeClick( wxCommandEvent& aEvent );
    void OnExportClick( wxCommandEvent& aEvent );
    void OnCloseClick( wxCommandEvent& aEvent );
    void OnAnimTimer( wxTimerEvent& aEvent );

    wxString ExtractPowerData();
    wxString AnalyzePower( const wxString& aPowerData );
    wxString CaptureSchematicImage();

    void PopulatePowerRails();
    void PopulateComponentList();


private:
    SCH_EDIT_FRAME*  m_parent;

    // UI Elements
    wxWindow*        m_titleLabel;      // PWR_SYNTH_LABEL
    wxTreeCtrl*      m_powerTree;
    wxListCtrl*      m_railList;
    wxListCtrl*      m_componentList;   // Component power list
    wxPanel*         m_analyzeBtn;
    wxTextCtrl*      m_analysisOutput;
    wxPanel*         m_exportBtn;
    wxPanel*         m_closeBtn;
    wxGauge*         m_progressGauge;
    wxWindow*        m_statusLabel;     // PWR_SYNTH_LABEL
    wxWindow*        m_summaryLabel;    // PWR_SYNTH_LABEL
    wxWindow*        m_totalPowerLabel; // PWR_SYNTH_LABEL - Total system power display
    wxPanel*         m_mainPanel;

    // Shared panels
    PANEL_AI_PROVIDER* m_aiProviderPanel;
    PANEL_AI_CONTEXT*  m_aiContextPanel;

    // Async request control
    /// Structure computed from the connection graph, shown before any model is asked and
    /// handed to it as established fact rather than something to re-derive.
    POWER_ANALYZER::RESULT             m_lastStructure;

    std::shared_ptr<std::atomic<bool>> m_alive;
    std::atomic<std::uint64_t>         m_requestToken;
    bool                               m_queryInProgress;


    // Animation
    wxTimer*         m_animTimer;
    float            m_animPhase;
    // Improved UI components
    AI_STATUS_INDICATOR* m_statusIndicator;
    AI_PROGRESS_BAR*     m_progressBarNew;
};

#endif // DIALOG_POWER_ANALYSIS_H
