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

#ifndef AI_PROVIDER_OPENAI_H
#define AI_PROVIDER_OPENAI_H

#include "ai_provider.h"

/**
 * OpenAI GPT provider implementation.
 * Supports GPT-4, GPT-4o, and other OpenAI models with vision capabilities.
 */
class OPENAI_PROVIDER : public AI_PROVIDER
{
public:
    OPENAI_PROVIDER();
    virtual ~OPENAI_PROVIDER() = default;

    wxString GetName() const override;
    wxString GetId() const override;
    bool SupportsVision() const override;
    std::vector<wxString> GetAvailableModels() const override;
    wxString GetDefaultModel() const override;
    bool IsConfigured() const override;

    AI_RESPONSE Query( const wxString& aPrompt ) override;
    AI_RESPONSE QueryWithImage( const wxString& aPrompt,
                                const wxString& aImageBase64,
                                const wxString& aMimeType = wxT( "image/png" ) ) override;
};

#endif // AI_PROVIDER_OPENAI_H
