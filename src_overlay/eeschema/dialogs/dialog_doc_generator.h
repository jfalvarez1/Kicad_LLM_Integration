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
 */

#ifndef DIALOG_DOC_GENERATOR_H
#define DIALOG_DOC_GENERATOR_H

#include <dialog_shim.h>
#include <wx/textctrl.h>
#include <wx/button.h>
#include <wx/stattext.h>
#include <wx/sizer.h>
#include <wx/choice.h>
#include <wx/checkbox.h>
#include <wx/gauge.h>
#include <wx/panel.h>
#include <wx/timer.h>
#include <atomic>
#include <cstdint>
#include <memory>
#include <dialogs/ai_ui_components.h>

class SCH_EDIT_FRAME;
class DOC_SYNTH_LABEL;
class DOC_NEON_BUTTON;
class PANEL_AI_PROVIDER;
class PANEL_AI_CONTEXT;

/**
 * Dialog for AI-powered schematic documentation generation
 * Features synthwave/retrowave dark theme with animations
 * Generates technical documentation in various formats using AI analysis
 * Supports Markdown, HTML, and plain text export
 */
class DIALOG_DOC_GENERATOR : public DIALOG_SHIM
{
public:
    DIALOG_DOC_GENERATOR( SCH_EDIT_FRAME* aParent );
    ~DIALOG_DOC_GENERATOR();

private:
    void OnGenerateClick( wxCommandEvent& aEvent );
    void OnExportClick( wxCommandEvent& aEvent );
    void OnCopyClick( wxCommandEvent& aEvent );
    void OnDocTypeChanged( wxCommandEvent& aEvent );
    void OnClose( wxCommandEvent& aEvent );
    void OnAnimTimer( wxTimerEvent& aEvent );

    wxString GenerateDocumentation( const wxString& aDocType );
    wxString GetSchematicContext();
    wxString CaptureSchematicImage();
    wxString GetDocTypePrompt( const wxString& aDocType );
    wxString GenerateHTMLReport( const wxString& aMarkdownContent );
    wxString ConvertMarkdownToHTML( const wxString& aMarkdown );
    wxString ProcessMarkdownText( const wxString& aMarkdown );
    wxString ProcessInlineMarkdown( const wxString& aText );
    wxString RenderBlockDiagramFromJSON( const wxString& aJsonStr );

    SCH_EDIT_FRAME*   m_parent;

    // UI Elements - Synthwave themed
    wxPanel*          m_mainPanel;
    wxChoice*         m_docTypeChoice;
    wxChoice*         m_exportFormatChoice;
    wxWindow*         m_includeImageCheck;   // DOC_SYNTH_CHECKBOX
    wxWindow*         m_includeBomCheck;     // DOC_SYNTH_CHECKBOX
    wxWindow*         m_includeNetlistCheck; // DOC_SYNTH_CHECKBOX
    wxTextCtrl*       m_outputText;
    DOC_NEON_BUTTON*  m_generateBtn;
    DOC_NEON_BUTTON*  m_exportBtn;
    DOC_NEON_BUTTON*  m_copyBtn;
    DOC_NEON_BUTTON*  m_closeBtn;
    wxGauge*          m_progressGauge;
    DOC_SYNTH_LABEL*  m_statusLabel;

    // Shared panels
    PANEL_AI_PROVIDER* m_aiProviderPanel;
    PANEL_AI_CONTEXT*  m_aiContextPanel;

    // Improved UI components
    AI_STATUS_INDICATOR* m_statusIndicator;
    AI_PROGRESS_BAR*     m_progressBarNew;

    // Async request control
    std::shared_ptr<std::atomic<bool>> m_alive;
    std::atomic<std::uint64_t>         m_requestToken;
    bool                               m_queryInProgress;

    // Animation
    wxTimer*          m_animTimer;
    float             m_animPhase;

    // State
    wxString          m_lastGeneratedContent;

    // Document type options
    static const wxString DOC_TYPE_DESCRIPTION;
    static const wxString DOC_TYPE_BLOCK_DIAGRAM;
    static const wxString DOC_TYPE_PIN_TABLE;
    static const wxString DOC_TYPE_DESIGN_NOTES;
    static const wxString DOC_TYPE_README;
    static const wxString DOC_TYPE_FULL_REPORT;
};

#endif // DIALOG_DOC_GENERATOR_H
