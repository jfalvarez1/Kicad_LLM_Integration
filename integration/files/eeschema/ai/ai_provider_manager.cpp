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

#include "ai_provider.h"
#include "ai_provider_gemini.h"
#include "ai_provider_openai.h"
#include "ai_provider_claude.h"
#include "ai_provider_ollama.h"
#include <wx/wx.h>
#include <wx/confbase.h>
#include <wx/fileconf.h>
#include <wx/filename.h>
#include <wx/stdpaths.h>
#include <wx/dir.h>

namespace
{

/**
 * Anthropic model names this fork used to ship that no longer resolve.
 *
 * Matched by prefix so the dated snapshot suffixes are covered too. Current model IDs
 * carry no date suffix, so any "claude-<n>-<date>" style name is by definition stale.
 */
bool IsRetiredModel( const wxString& aModel )
{
    static const wxString retired[] = {
        wxT( "claude-sonnet-4-2025" ), wxT( "claude-opus-4-2025" ),
        wxT( "claude-3-5-sonnet" ),    wxT( "claude-3-5-haiku" ),
        wxT( "claude-3-opus" ),        wxT( "claude-3-sonnet" ),
        wxT( "claude-3-haiku" ),       wxT( "claude-2" ),
        wxT( "claude-instant" )
    };

    for( const wxString& name : retired )
    {
        if( aModel.StartsWith( name ) )
            return true;
    }

    return false;
}

} // namespace

// Static singleton instance
AI_PROVIDER_MANAGER& AI_PROVIDER_MANAGER::Instance()
{
    static AI_PROVIDER_MANAGER instance;
    return instance;
}


AI_PROVIDER_MANAGER::AI_PROVIDER_MANAGER() :
    m_currentType( AI_PROVIDER_TYPE::GEMINI )
{
    // Create all provider instances
    m_providers[AI_PROVIDER_TYPE::GEMINI] = std::make_shared<GEMINI_PROVIDER>();
    m_providers[AI_PROVIDER_TYPE::OPENAI] = std::make_shared<OPENAI_PROVIDER>();
    m_providers[AI_PROVIDER_TYPE::CLAUDE] = std::make_shared<CLAUDE_PROVIDER>();
    m_providers[AI_PROVIDER_TYPE::OLLAMA] = std::make_shared<OLLAMA_PROVIDER>();

    // Load saved settings
    LoadSettings();
}


std::shared_ptr<AI_PROVIDER> AI_PROVIDER_MANAGER::GetProvider( AI_PROVIDER_TYPE aType )
{
    auto it = m_providers.find( aType );
    if( it != m_providers.end() )
        return it->second;
    return nullptr;
}


std::shared_ptr<AI_PROVIDER> AI_PROVIDER_MANAGER::GetCurrentProvider()
{
    return GetProvider( m_currentType );
}


void AI_PROVIDER_MANAGER::SetCurrentProvider( AI_PROVIDER_TYPE aType )
{
    m_currentType = aType;
    SaveSettings();
}


std::vector<std::pair<AI_PROVIDER_TYPE, wxString>> AI_PROVIDER_MANAGER::GetAvailableProviders() const
{
    std::vector<std::pair<AI_PROVIDER_TYPE, wxString>> providers;

    for( const auto& [type, provider] : m_providers )
    {
        if( provider )
        {
            providers.push_back( { type, provider->GetName() } );
        }
    }

    return providers;
}


void AI_PROVIDER_MANAGER::ConfigureProvider( AI_PROVIDER_TYPE aType, const AI_PROVIDER_CONFIG& aConfig )
{
    auto provider = GetProvider( aType );
    if( provider )
    {
        provider->Configure( aConfig );
        SaveSettings();
    }
}


void AI_PROVIDER_MANAGER::LoadSettings()
{
    wxString configPath = wxStandardPaths::Get().GetUserConfigDir();
    configPath += wxFileName::GetPathSeparator();
    configPath += wxT( "kicad" );
    configPath += wxFileName::GetPathSeparator();
    configPath += wxT( "ai_providers.ini" );

    wxFileConfig config( wxEmptyString, wxEmptyString, configPath );

    // Load current provider selection
    wxString currentProvider = config.Read( wxT( "/General/CurrentProvider" ), wxT( "gemini" ) );
    if( currentProvider == wxT( "gemini" ) )
        m_currentType = AI_PROVIDER_TYPE::GEMINI;
    else if( currentProvider == wxT( "openai" ) )
        m_currentType = AI_PROVIDER_TYPE::OPENAI;
    else if( currentProvider == wxT( "claude" ) )
        m_currentType = AI_PROVIDER_TYPE::CLAUDE;
    else if( currentProvider == wxT( "ollama" ) )
        m_currentType = AI_PROVIDER_TYPE::OLLAMA;

    // Load Gemini settings
    auto gemini = GetProvider( AI_PROVIDER_TYPE::GEMINI );
    if( gemini )
    {
        AI_PROVIDER_CONFIG cfg = gemini->GetConfig();
        cfg.apiKey = config.Read( wxT( "/Gemini/ApiKey" ), wxEmptyString );
        cfg.apiEndpoint = config.Read( wxT( "/Gemini/ApiEndpoint" ), cfg.apiEndpoint );
        cfg.model = config.Read( wxT( "/Gemini/Model" ), gemini->GetDefaultModel() );
        config.Read( wxT( "/Gemini/MaxTokens" ), &cfg.maxTokens, 8192 );
        double temp;
        config.Read( wxT( "/Gemini/Temperature" ), &temp, 0.7 );
        cfg.temperature = static_cast<float>( temp );
        config.Read( wxT( "/Gemini/TimeoutSeconds" ), &cfg.timeoutSeconds, cfg.timeoutSeconds );
        gemini->Configure( cfg );
    }

    // Load OpenAI settings
    auto openai = GetProvider( AI_PROVIDER_TYPE::OPENAI );
    if( openai )
    {
        AI_PROVIDER_CONFIG cfg = openai->GetConfig();
        cfg.apiKey = config.Read( wxT( "/OpenAI/ApiKey" ), wxEmptyString );
        cfg.apiEndpoint = config.Read( wxT( "/OpenAI/ApiEndpoint" ), cfg.apiEndpoint );
        cfg.model = config.Read( wxT( "/OpenAI/Model" ), openai->GetDefaultModel() );
        config.Read( wxT( "/OpenAI/MaxTokens" ), &cfg.maxTokens, 4096 );
        double temp;
        config.Read( wxT( "/OpenAI/Temperature" ), &temp, 0.7 );
        cfg.temperature = static_cast<float>( temp );
        config.Read( wxT( "/OpenAI/TimeoutSeconds" ), &cfg.timeoutSeconds, cfg.timeoutSeconds );
        openai->Configure( cfg );
    }

    // Load Claude settings
    auto claude = GetProvider( AI_PROVIDER_TYPE::CLAUDE );
    if( claude )
    {
        AI_PROVIDER_CONFIG cfg = claude->GetConfig();
        cfg.apiKey = config.Read( wxT( "/Claude/ApiKey" ), wxEmptyString );
        cfg.apiEndpoint = config.Read( wxT( "/Claude/ApiEndpoint" ), cfg.apiEndpoint );
        cfg.model = config.Read( wxT( "/Claude/Model" ), claude->GetDefaultModel() );
        config.Read( wxT( "/Claude/MaxTokens" ), &cfg.maxTokens, 16000 );
        double temp;
        config.Read( wxT( "/Claude/Temperature" ), &temp, 0.7 );
        cfg.temperature = static_cast<float>( temp );
        config.Read( wxT( "/Claude/TimeoutSeconds" ), &cfg.timeoutSeconds, cfg.timeoutSeconds );

        // A config written by an older build can still name a model that Anthropic has
        // since retired, which would fail every request with a 404. Fall back to the
        // provider default rather than letting the stale name through.
        if( IsRetiredModel( cfg.model ) )
            cfg.model = claude->GetDefaultModel();

        claude->Configure( cfg );
    }

    // Load Ollama settings
    auto ollama = GetProvider( AI_PROVIDER_TYPE::OLLAMA );
    if( ollama )
    {
        AI_PROVIDER_CONFIG cfg = ollama->GetConfig();
        cfg.apiEndpoint = config.Read( wxT( "/Ollama/Endpoint" ), wxT( "http://localhost:11434" ) );
        cfg.model = config.Read( wxT( "/Ollama/Model" ), ollama->GetDefaultModel() );
        config.Read( wxT( "/Ollama/MaxTokens" ), &cfg.maxTokens, 4096 );
        double temp;
        config.Read( wxT( "/Ollama/Temperature" ), &temp, 0.7 );
        cfg.temperature = static_cast<float>( temp );
        config.Read( wxT( "/Ollama/TimeoutSeconds" ), &cfg.timeoutSeconds, cfg.timeoutSeconds );
        ollama->Configure( cfg );
    }
}


void AI_PROVIDER_MANAGER::SaveSettings()
{
    wxString configDir = wxStandardPaths::Get().GetUserConfigDir();
    configDir += wxFileName::GetPathSeparator();
    configDir += wxT( "kicad" );

    // Ensure config directory exists
    if( !wxDirExists( configDir ) )
        wxMkdir( configDir );

    wxString configPath = configDir + wxFileName::GetPathSeparator() + wxT( "ai_providers.ini" );
    wxFileConfig config( wxEmptyString, wxEmptyString, configPath );

    // Save current provider selection
    wxString currentProvider;
    switch( m_currentType )
    {
    case AI_PROVIDER_TYPE::GEMINI: currentProvider = wxT( "gemini" ); break;
    case AI_PROVIDER_TYPE::OPENAI: currentProvider = wxT( "openai" ); break;
    case AI_PROVIDER_TYPE::CLAUDE: currentProvider = wxT( "claude" ); break;
    case AI_PROVIDER_TYPE::OLLAMA: currentProvider = wxT( "ollama" ); break;
    }
    config.Write( wxT( "/General/CurrentProvider" ), currentProvider );

    // Save Gemini settings
    auto gemini = GetProvider( AI_PROVIDER_TYPE::GEMINI );
    if( gemini )
    {
        const AI_PROVIDER_CONFIG& cfg = gemini->GetConfig();
        config.Write( wxT( "/Gemini/ApiKey" ), cfg.apiKey );
        config.Write( wxT( "/Gemini/ApiEndpoint" ), cfg.apiEndpoint );
        config.Write( wxT( "/Gemini/Model" ), cfg.model );
        config.Write( wxT( "/Gemini/MaxTokens" ), cfg.maxTokens );
        config.Write( wxT( "/Gemini/Temperature" ), static_cast<double>( cfg.temperature ) );
        config.Write( wxT( "/Gemini/TimeoutSeconds" ), cfg.timeoutSeconds );
    }

    // Save OpenAI settings
    auto openai = GetProvider( AI_PROVIDER_TYPE::OPENAI );
    if( openai )
    {
        const AI_PROVIDER_CONFIG& cfg = openai->GetConfig();
        config.Write( wxT( "/OpenAI/ApiKey" ), cfg.apiKey );
        config.Write( wxT( "/OpenAI/ApiEndpoint" ), cfg.apiEndpoint );
        config.Write( wxT( "/OpenAI/Model" ), cfg.model );
        config.Write( wxT( "/OpenAI/MaxTokens" ), cfg.maxTokens );
        config.Write( wxT( "/OpenAI/Temperature" ), static_cast<double>( cfg.temperature ) );
        config.Write( wxT( "/OpenAI/TimeoutSeconds" ), cfg.timeoutSeconds );
    }

    // Save Claude settings
    auto claude = GetProvider( AI_PROVIDER_TYPE::CLAUDE );
    if( claude )
    {
        const AI_PROVIDER_CONFIG& cfg = claude->GetConfig();
        config.Write( wxT( "/Claude/ApiKey" ), cfg.apiKey );
        config.Write( wxT( "/Claude/ApiEndpoint" ), cfg.apiEndpoint );
        config.Write( wxT( "/Claude/Model" ), cfg.model );
        config.Write( wxT( "/Claude/MaxTokens" ), cfg.maxTokens );
        config.Write( wxT( "/Claude/Temperature" ), static_cast<double>( cfg.temperature ) );
        config.Write( wxT( "/Claude/TimeoutSeconds" ), cfg.timeoutSeconds );
    }

    // Save Ollama settings
    auto ollama = GetProvider( AI_PROVIDER_TYPE::OLLAMA );
    if( ollama )
    {
        const AI_PROVIDER_CONFIG& cfg = ollama->GetConfig();
        config.Write( wxT( "/Ollama/Endpoint" ), cfg.apiEndpoint );
        config.Write( wxT( "/Ollama/Model" ), cfg.model );
        config.Write( wxT( "/Ollama/MaxTokens" ), cfg.maxTokens );
        config.Write( wxT( "/Ollama/Temperature" ), static_cast<double>( cfg.temperature ) );
        config.Write( wxT( "/Ollama/TimeoutSeconds" ), cfg.timeoutSeconds );
    }

    config.Flush();
}
