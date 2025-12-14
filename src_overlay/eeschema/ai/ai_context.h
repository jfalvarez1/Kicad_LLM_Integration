/*
 * Shared AI schematic context builder.
 * Centralizes context extraction and scope control for AI dialogs.
 */

#ifndef AI_CONTEXT_H
#define AI_CONTEXT_H

#include <wx/string.h>

class SCH_EDIT_FRAME;

namespace AI_CONTEXT
{
    enum class SCOPE
    {
        SELECTION,
        CURRENT_SHEET,
        HIERARCHY,
        WHOLE_PROJECT
    };

    struct OPTIONS
    {
        bool   includeComponents = true;
        bool   includeLabels = true;
        bool   includeNets = true;
        bool   includePowerRails = true;
        size_t maxPinsPerSymbol = 5;
    };

    wxString BuildContext( SCH_EDIT_FRAME* aFrame,
                           SCOPE aScope,
                           const OPTIONS& aOpts = OPTIONS() );
}

#endif // AI_CONTEXT_H

