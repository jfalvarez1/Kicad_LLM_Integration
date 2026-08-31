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

    /**
     * Shared instructions prepended to every AI dialog's prompt.
     *
     * Written against observed failure modes rather than in the abstract. Validating a
     * local 8B model against KiCad's pic_programmer demo (see
     * docs/local-model-validation.md) showed it reads a schematic well and does simple
     * algebra correctly, but states component values with total confidence while being
     * badly wrong - it proposed a 2.2 uH inductor for a 12 V to 3.3 V 200 mA buck, which
     * is roughly 36x too small and gives more ripple current than load current. It also
     * asserted a part lacked a capability it has, and contradicted itself within one
     * paragraph.
     *
     * These rules make the model show the equation it used, sanity-check the result, and
     * separate what the schematic says from what it is guessing.
     */
    wxString EngineeringPreamble();
}

#endif // AI_CONTEXT_H

