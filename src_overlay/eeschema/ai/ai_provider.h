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

#ifndef AI_PROVIDER_H
#define AI_PROVIDER_H

#include <wx/string.h>
#include <memory>
#include <vector>
#include <map>
#include <functional>

/**
 * Callback for streaming responses
 */
using AI_STREAM_CALLBACK = std::function<void( const wxString& aChunk, bool aDone )>;

/**
 * Response structure from AI providers
 */
struct AI_RESPONSE
{
    bool        success = false;
    wxString    text;
    wxString    error;
    int         inputTokens = 0;
    int         outputTokens = 0;
};

/**
 * Configuration for AI providers
 */
struct AI_PROVIDER_CONFIG
{
    wxString apiKey;
    wxString apiEndpoint;
    wxString model;
    int      maxTokens = 4096;
    float    temperature = 0.7f;
    int      timeoutSeconds = 120;
};

/**
 * Base class for AI/LLM providers.
 * Provides a common interface for different AI services (Gemini, OpenAI, Claude, Ollama).
 */
class AI_PROVIDER
{
public:
    virtual ~AI_PROVIDER() = default;

    /**
     * Get the display name of this provider
     */
    virtual wxString GetName() const = 0;

    /**
     * Get the provider identifier (e.g., "gemini", "openai", "claude", "ollama")
     */
    virtual wxString GetId() const = 0;

    /**
     * Check if this provider supports vision/image analysis
     */
    virtual bool SupportsVision() const = 0;

    /**
     * Check if this provider supports streaming responses
     */
    virtual bool SupportsStreaming() const { return false; }

    /**
     * Get available models for this provider
     */
    virtual std::vector<wxString> GetAvailableModels() const = 0;

    /**
     * Get the default model for this provider
     */
    virtual wxString GetDefaultModel() const = 0;

    /**
     * Configure the provider with API key and settings
     */
    virtual void Configure( const AI_PROVIDER_CONFIG& aConfig ) { m_config = aConfig; }

    /**
     * Get current configuration
     */
    const AI_PROVIDER_CONFIG& GetConfig() const { return m_config; }

    /**
     * Check if the provider is properly configured (has API key, etc.)
     */
    virtual bool IsConfigured() const = 0;

    /**
     * Send a text-only query to the AI
     * @param aPrompt The prompt to send
     * @return AI_RESPONSE with the result
     */
    virtual AI_RESPONSE Query( const wxString& aPrompt ) = 0;

    /**
     * Send a query with an image (for vision-capable models)
     * @param aPrompt The text prompt
     * @param aImageBase64 Base64-encoded image data
     * @param aMimeType Image MIME type (e.g., "image/png")
     * @return AI_RESPONSE with the result
     */
    virtual AI_RESPONSE QueryWithImage( const wxString& aPrompt,
                                        const wxString& aImageBase64,
                                        const wxString& aMimeType = wxT( "image/png" ) ) = 0;

    /**
     * Stream a query response (for providers that support it)
     * @param aPrompt The prompt to send
     * @param aCallback Callback function for each chunk of response
     * @return true if streaming started successfully
     */
    virtual bool StreamQuery( const wxString& aPrompt, AI_STREAM_CALLBACK aCallback )
    {
        // Default implementation: non-streaming fallback
        AI_RESPONSE response = Query( aPrompt );
        if( aCallback )
            aCallback( response.success ? response.text : response.error, true );
        return response.success;
    }

protected:
    AI_PROVIDER_CONFIG m_config;

    /**
     * Helper to perform HTTP POST request using CURL
     */
    static wxString HttpPost( const wxString& aUrl,
                              const wxString& aBody,
                              const wxString& aContentType = wxT( "application/json" ),
                              const std::vector<wxString>& aHeaders = {},
                              int aTimeoutSeconds = 120 );
};


/**
 * Enumeration of available AI providers
 */
enum class AI_PROVIDER_TYPE
{
    GEMINI,
    OPENAI,
    CLAUDE,
    OLLAMA
};


/**
 * Factory and manager for AI providers
 */
class AI_PROVIDER_MANAGER
{
public:
    static AI_PROVIDER_MANAGER& Instance();

    /**
     * Get a provider by type
     */
    std::shared_ptr<AI_PROVIDER> GetProvider( AI_PROVIDER_TYPE aType );

    /**
     * Get the currently selected provider
     */
    std::shared_ptr<AI_PROVIDER> GetCurrentProvider();

    /**
     * Set the current provider
     */
    void SetCurrentProvider( AI_PROVIDER_TYPE aType );

    /**
     * Get the current provider type
     */
    AI_PROVIDER_TYPE GetCurrentType() const { return m_currentType; }

    /**
     * Get list of all available providers
     */
    std::vector<std::pair<AI_PROVIDER_TYPE, wxString>> GetAvailableProviders() const;

    /**
     * Configure a provider
     */
    void ConfigureProvider( AI_PROVIDER_TYPE aType, const AI_PROVIDER_CONFIG& aConfig );

    /**
     * Load provider configurations from settings
     */
    void LoadSettings();

    /**
     * Save provider configurations to settings
     */
    void SaveSettings();

private:
    AI_PROVIDER_MANAGER();
    ~AI_PROVIDER_MANAGER() = default;

    AI_PROVIDER_TYPE                                       m_currentType;
    std::map<AI_PROVIDER_TYPE, std::shared_ptr<AI_PROVIDER>> m_providers;
};

#endif // AI_PROVIDER_H
