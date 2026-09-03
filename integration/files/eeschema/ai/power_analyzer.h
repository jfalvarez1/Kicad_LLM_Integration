/*
 * Deterministic power-distribution analysis.
 *
 * This file contains no AI. It lives beside the AI sources because it feeds the Power
 * Analysis dialog, but everything here is computed from the schematic's connection graph
 * and is exact, fast and repeatable.
 *
 * It exists because the dialog used to ask a language model to produce a per-rail current
 * table from a flat list of components with no connectivity information attached - a
 * question that cannot be answered from the data it was given. The model spent entire
 * 24576-token budgets reasoning and returned nothing at all. Rail membership, sources and
 * missing decoupling are graph problems; code answers them in milliseconds and is right
 * every time.
 *
 * The model still has a job, but it is the one it is good at: taking these findings and
 * saying which of them matter and why. See DIALOG_POWER_ANALYSIS.
 */

#ifndef POWER_ANALYZER_H
#define POWER_ANALYZER_H

#include <wx/string.h>
#include <vector>
#include <ai/ai_context.h>

class SCH_EDIT_FRAME;

namespace POWER_ANALYZER
{

/**
 * One pin sitting on a rail.
 */
struct PIN_REF
{
    wxString reference;      ///< R1, U3, #PWR01
    wxString pinNumber;
    wxString pinName;        ///< VCC, GND, VOUT
    wxString symbolValue;
    bool     isPowerOutput = false;   ///< a power-output pin: regulator output, or a flag
    bool     isPowerInput = false;    ///< consumes it (an IC's VCC pin)

    /// True for a PWR_FLAG. It carries a power-output pin so ERC stops complaining, but
    /// it supplies nothing - it is the draughtsman asserting the rail is fed from off
    /// this sheet. Counting it as a source would report a rail with no supply on the
    /// schematic as healthy, which is the opposite of useful.
    bool     isPowerFlag = false;
};

/**
 * A net carrying power, with everything attached to it.
 */
struct RAIL
{
    wxString             name;
    bool                 isGround = false;
    std::vector<PIN_REF> pins;
    std::vector<PIN_REF> sources;        ///< real drivers: power-output pins, flags excluded
    std::vector<PIN_REF> flags;          ///< PWR_FLAGs asserting it is fed from elsewhere
    std::vector<wxString> decouplingCaps; ///< capacitor refs bridging this rail to a ground
    int                  icCount = 0;    ///< multi-pin parts drawing from it
};

enum class SEVERITY
{
    INFO,
    WARNING,
    FAILURE
};

/**
 * Something worth telling the engineer, derived from the graph rather than guessed.
 */
struct FINDING
{
    SEVERITY severity = SEVERITY::INFO;
    wxString code;        ///< stable identifier, e.g. RAIL_NO_SOURCE
    wxString subject;     ///< the rail or reference it concerns
    wxString message;
};

struct RESULT
{
    std::vector<RAIL>    rails;
    std::vector<FINDING> findings;
    bool                 connectivityAvailable = false;  ///< false if the graph was empty
};

/**
 * Walk the schematic's connection graph and report its power structure.
 *
 * Returns rails with real pin membership - which is precisely what the old text dump
 * lacked. A rail is any net carrying at least one power-input or power-output pin.
 */
RESULT Analyze( SCH_EDIT_FRAME* aFrame, AI_CONTEXT::SCOPE aScope );

/**
 * Render a result as the text the dialog shows, with no model involved.
 */
wxString FormatReport( const RESULT& aResult );

/**
 * Render a result compactly for handing to a model to prioritise and explain.
 */
wxString FormatForAI( const RESULT& aResult );

wxString SeverityLabel( SEVERITY aSeverity );

}  // namespace POWER_ANALYZER

#endif  // POWER_ANALYZER_H
