/*
 * Shared AI Provider Selection Panel
 * Provides consistent provider/model/config UX across all AI dialogs.
 */

#ifndef PANEL_AI_PROVIDER_H
#define PANEL_AI_PROVIDER_H

#include <wx/panel.h>
#include <wx/choice.h>
#include <ai/ai_provider.h>
#include <dialogs/ai_ui_components.h>

/**
 * PANEL_AI_PROVIDER
 *
 * - Provider dropdown (Gemini, OpenAI, Claude, Ollama)
 * - Model dropdown per provider
 * - CONFIG button for API key/endpoint
 * - Inline status label (configured / needs key / vision support)
 */
class PANEL_AI_PROVIDER : public wxPanel
{
public:
    PANEL_AI_PROVIDER( wxWindow* aParent,
                       const wxColour& aGlowColor = AI_COLORS::NEON_YELLOW );

    void SetControlsEnabled( bool enabled );

private:
    void PopulateProviders();
    void PopulateModels();
    void UpdateProviderStatus();

    void OnProviderChanged( wxCommandEvent& aEvent );
    void OnModelChanged( wxCommandEvent& aEvent );
    void OnSettingsClick( wxCommandEvent& aEvent );

    wxChoice*             m_providerChoice;
    wxChoice*             m_modelChoice;
    AI_TRANSPARENT_LABEL* m_providerLabel;
    AI_TRANSPARENT_LABEL* m_modelLabel;
    AI_TRANSPARENT_LABEL* m_statusLabel;
    AI_NEON_BUTTON*       m_settingsButton;
    wxColour              m_glowColor;
};

#endif // PANEL_AI_PROVIDER_H

