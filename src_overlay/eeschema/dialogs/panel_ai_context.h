/*
 * Shared AI Context Scope Panel
 * Lets users choose what schematic scope is sent to AI.
 */

#ifndef PANEL_AI_CONTEXT_H
#define PANEL_AI_CONTEXT_H

#include <wx/panel.h>
#include <wx/choice.h>
#include <dialogs/ai_ui_components.h>
#include <ai/ai_context.h>

class PANEL_AI_CONTEXT : public wxPanel
{
public:
    PANEL_AI_CONTEXT( wxWindow* aParent,
                      AI_CONTEXT::SCOPE aDefaultScope = AI_CONTEXT::SCOPE::CURRENT_SHEET );

    AI_CONTEXT::SCOPE GetScope() const;

    void SetControlsEnabled( bool enabled );

private:
    wxChoice*             m_scopeChoice;
    AI_TRANSPARENT_LABEL* m_scopeLabel;
};

#endif // PANEL_AI_CONTEXT_H
