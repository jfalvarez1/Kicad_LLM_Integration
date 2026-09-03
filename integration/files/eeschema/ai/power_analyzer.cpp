/*
 * Deterministic power-distribution analysis. See power_analyzer.h for why this exists.
 */

#include <ai/power_analyzer.h>

#include <sch_edit_frame.h>
#include <schematic.h>
#include <sch_screen.h>
#include <sch_symbol.h>
#include <sch_pin.h>
#include <sch_sheet.h>
#include <sch_sheet_path.h>
#include <sch_connection.h>
#include <connection_graph.h>
#include <pin_type.h>
#include <tool/selection.h>

#include <algorithm>
#include <map>
#include <set>

namespace
{

/**
 * Ground is treated separately: a ground net has no "source" in the sense that matters,
 * and reporting every board's GND as undriven would bury the findings that are real.
 */
bool LooksLikeGround( const wxString& aNetName )
{
    wxString name = aNetName.Upper();

    // Net names arrive decorated with their sheet path, e.g. "/sheet1/GND".
    if( name.Contains( wxT( "/" ) ) )
        name = name.AfterLast( '/' );

    return name == wxT( "GND" ) || name == wxT( "GNDA" ) || name == wxT( "GNDD" )
           || name == wxT( "AGND" ) || name == wxT( "DGND" ) || name == wxT( "VSS" )
           || name == wxT( "VSSA" ) || name == wxT( "0V" ) || name == wxT( "EARTH" )
           || name.StartsWith( wxT( "GND_" ) );
}


/**
 * A power symbol's own pin is not a component connection - #PWR01 is the draughting
 * symbol for the rail, not something that consumes from it.
 */
bool IsPowerSymbolRef( const wxString& aRef )
{
    return aRef.StartsWith( wxT( "#" ) );
}


/**
 * A PWR_FLAG is drawn as #FLG<n> and exists purely to silence ERC on a rail fed from
 * off-sheet. It has a power-output pin, so treating pin type alone as "has a source"
 * would call an unsupplied rail healthy.
 */
bool IsPowerFlagRef( const wxString& aRef )
{
    return aRef.StartsWith( wxT( "#FLG" ) );
}


bool IsCapacitorRef( const wxString& aRef )
{
    if( aRef.IsEmpty() || IsPowerSymbolRef( aRef ) )
        return false;

    // C12, C7 - but not CONN1 or CN3, which also start with C.
    return aRef[0] == 'C' && aRef.length() > 1 && wxIsdigit( aRef[1] );
}


wxString ShortNetName( const wxString& aNetName )
{
    if( aNetName.Contains( wxT( "/" ) ) )
    {
        const wxString tail = aNetName.AfterLast( '/' );

        if( !tail.IsEmpty() )
            return tail;
    }

    return aNetName;
}

}  // namespace


wxString POWER_ANALYZER::SeverityLabel( SEVERITY aSeverity )
{
    switch( aSeverity )
    {
    case SEVERITY::FAILURE: return wxT( "FAIL" );
    case SEVERITY::WARNING: return wxT( "WARN" );
    default:                return wxT( "INFO" );
    }
}


POWER_ANALYZER::RESULT POWER_ANALYZER::Analyze( SCH_EDIT_FRAME* aFrame, AI_CONTEXT::SCOPE aScope )
{
    RESULT result;

    if( !aFrame )
        return result;

    // Every pin found, grouped by the net it actually sits on. This is the piece the old
    // text dump never had: it listed components and rails side by side with nothing
    // linking them, so no reader - model or otherwise - could tell what was on what.
    std::map<wxString, std::vector<PIN_REF>> pinsByNet;

    // Capacitor reference -> the set of nets its pins touch, so a decoupling cap can be
    // recognised as one bridging a rail to a ground.
    std::map<wxString, std::set<wxString>> capacitorNets;

    // Symbol reference -> how many pins it has, to tell an IC from a two-pin part.
    std::map<wxString, size_t> pinCountByRef;

    auto collectSymbol = [&]( SCH_SYMBOL* aSymbol, const SCH_SHEET_PATH& aSheet )
    {
        if( !aSymbol )
            return;

        const wxString ref = aSymbol->GetRef( &aSheet );
        const wxString value = aSymbol->GetValue( true, &aSheet, false );

        std::vector<SCH_PIN*> pins = aSymbol->GetPins( &aSheet );
        pinCountByRef[ref] = pins.size();

        for( SCH_PIN* pin : pins )
        {
            if( !pin )
                continue;

            SCH_CONNECTION* conn = pin->Connection( &aSheet );

            if( !conn || conn->Name().IsEmpty() )
                continue;

            const wxString netName = conn->Name();
            const ELECTRICAL_PINTYPE type = pin->GetType();

            PIN_REF entry;
            entry.reference = ref;
            entry.pinNumber = pin->GetShownNumber();
            entry.pinName = pin->GetShownName();
            entry.symbolValue = value;
            entry.isPowerOutput = ( type == ELECTRICAL_PINTYPE::PT_POWER_OUT );
            entry.isPowerFlag = IsPowerFlagRef( ref );
            entry.isPowerInput = ( type == ELECTRICAL_PINTYPE::PT_POWER_IN );

            pinsByNet[netName].push_back( entry );

            if( IsCapacitorRef( ref ) )
                capacitorNets[ref].insert( netName );
        }
    };

    // Scope selection mirrors the other AI dialogs so the CONTEXT control means the same
    // thing everywhere.
    if( aScope == AI_CONTEXT::SCOPE::SELECTION )
    {
        SELECTION& selection = aFrame->GetCurrentSelection();

        for( EDA_ITEM* item : selection )
        {
            if( SCH_SYMBOL* symbol = dynamic_cast<SCH_SYMBOL*>( item ) )
                collectSymbol( symbol, aFrame->GetCurrentSheet() );
        }
    }
    else if( aScope == AI_CONTEXT::SCOPE::CURRENT_SHEET )
    {
        if( SCH_SCREEN* screen = aFrame->GetScreen() )
        {
            for( SCH_ITEM* item : screen->Items().OfType( SCH_SYMBOL_T ) )
                collectSymbol( static_cast<SCH_SYMBOL*>( item ), aFrame->GetCurrentSheet() );
        }
    }
    else
    {
        SCH_SHEET_LIST sheetList = aFrame->Schematic().Hierarchy();

        for( SCH_SHEET_PATH& sheet : sheetList )
        {
            SCH_SCREEN* screen = sheet.LastScreen();

            if( !screen )
                continue;

            for( SCH_ITEM* item : screen->Items().OfType( SCH_SYMBOL_T ) )
                collectSymbol( static_cast<SCH_SYMBOL*>( item ), sheet );
        }
    }

    result.connectivityAvailable = !pinsByNet.empty();

    if( !result.connectivityAvailable )
        return result;

    // --- which nets are power nets, and which of those are grounds
    std::set<wxString> groundNets;

    for( const auto& [netName, pins] : pinsByNet )
    {
        if( LooksLikeGround( netName ) )
            groundNets.insert( netName );
    }

    for( const auto& [netName, pins] : pinsByNet )
    {
        const bool isGround = groundNets.count( netName ) > 0;

        const bool carriesPower =
                isGround
                || std::any_of( pins.begin(), pins.end(),
                                []( const PIN_REF& p )
                                { return p.isPowerInput || p.isPowerOutput; } );

        if( !carriesPower )
            continue;

        RAIL rail;
        rail.name = netName;
        rail.isGround = isGround;
        rail.pins = pins;

        for( const PIN_REF& pin : pins )
        {
            if( pin.isPowerOutput )
            {
                if( pin.isPowerFlag )
                    rail.flags.push_back( pin );
                else
                    rail.sources.push_back( pin );
            }

            // A part with a power-input pin and more than two pins is drawing supply for
            // real logic, as opposed to a decoupling capacitor or a pull-up.
            if( pin.isPowerInput && !IsPowerSymbolRef( pin.reference )
                && pinCountByRef[pin.reference] > 2 )
            {
                rail.icCount++;
            }
        }

        result.rails.push_back( rail );
    }

    // --- decoupling: a capacitor with one pin on the rail and another on a ground
    for( RAIL& rail : result.rails )
    {
        if( rail.isGround )
            continue;

        for( const auto& [capRef, nets] : capacitorNets )
        {
            if( !nets.count( rail.name ) )
                continue;

            const bool touchesGround =
                    std::any_of( nets.begin(), nets.end(),
                                 [&]( const wxString& n ) { return groundNets.count( n ) > 0; } );

            if( touchesGround )
                rail.decouplingCaps.push_back( capRef );
        }
    }

    std::sort( result.rails.begin(), result.rails.end(),
               []( const RAIL& a, const RAIL& b )
               {
                   if( a.isGround != b.isGround )
                       return !a.isGround;      // supplies first, grounds last

                   return a.pins.size() > b.pins.size();
               } );

    // --- findings
    for( const RAIL& rail : result.rails )
    {
        const wxString shortName = ShortNetName( rail.name );

        if( rail.isGround )
            continue;

        if( rail.sources.empty() && rail.flags.empty() )
        {
            // The same condition ERC reports as "power input not driven". Worth repeating
            // here because it is the single most common reason a board does not come up.
            FINDING f;
            f.severity = SEVERITY::FAILURE;
            f.code = wxT( "RAIL_NO_SOURCE" );
            f.subject = shortName;
            f.message = wxString::Format(
                    wxT( "%s has no power-output pin driving it. Nothing on this "
                         "schematic supplies it - add the regulator or connector pin that "
                         "does, or a PWR_FLAG if it is fed from off-board." ),
                    shortName );
            result.findings.push_back( f );
        }
        else if( rail.sources.empty() )
        {
            // Flagged, not fed. ERC is satisfied and the schematic looks complete, which
            // is exactly why this is worth saying out loud: if the rail was meant to be
            // generated on this board, the regulator is simply missing and nothing else
            // will tell you.
            wxString flagRefs;

            for( const PIN_REF& flag : rail.flags )
                flagRefs += ( flagRefs.IsEmpty() ? wxT( "" ) : wxT( ", " ) ) + flag.reference;

            FINDING f;
            f.severity = SEVERITY::INFO;
            f.code = wxT( "RAIL_FLAG_ONLY" );
            f.subject = shortName;
            f.message = wxString::Format(
                    wxT( "%s is driven only by a PWR_FLAG (%s), so it is asserted to come "
                         "from off this schematic. Correct if it arrives on a connector; "
                         "wrong if something here was meant to generate it." ),
                    shortName, flagRefs );
            result.findings.push_back( f );
        }
        else
        {
            std::set<wxString> sourceRefs;

            for( const PIN_REF& src : rail.sources )
                sourceRefs.insert( src.reference );

            if( sourceRefs.size() > 1 )
            {
                wxString refs;

                for( const wxString& ref : sourceRefs )
                    refs += ( refs.IsEmpty() ? wxT( "" ) : wxT( ", " ) ) + ref;

                FINDING f;
                f.severity = SEVERITY::WARNING;
                f.code = wxT( "RAIL_MULTIPLE_SOURCES" );
                f.subject = shortName;
                f.message = wxString::Format(
                        wxT( "%s is driven by more than one source (%s). If these are not "
                             "meant to be tied together, this is a short between supplies." ),
                        shortName, refs );
                result.findings.push_back( f );
            }
        }

        if( rail.icCount > 0 && rail.decouplingCaps.empty() )
        {
            FINDING f;
            f.severity = SEVERITY::WARNING;
            f.code = wxT( "RAIL_NO_DECOUPLING" );
            f.subject = shortName;
            f.message = wxString::Format(
                    wxT( "%s feeds %d multi-pin part(s) but no capacitor connects it to a "
                         "ground net anywhere on the schematic." ),
                    shortName, rail.icCount );
            result.findings.push_back( f );
        }

        if( rail.pins.size() == 1 )
        {
            FINDING f;
            f.severity = SEVERITY::INFO;
            f.code = wxT( "RAIL_SINGLE_PIN" );
            f.subject = shortName;
            f.message = wxString::Format(
                    wxT( "%s reaches only one pin. Often a mistyped net label that has "
                         "silently split a rail in two." ),
                    shortName );
            result.findings.push_back( f );
        }
    }

    std::stable_sort( result.findings.begin(), result.findings.end(),
                      []( const FINDING& a, const FINDING& b )
                      { return a.severity > b.severity; } );

    return result;
}


wxString POWER_ANALYZER::FormatReport( const RESULT& aResult )
{
    wxString out;

    if( !aResult.connectivityAvailable )
    {
        return wxT( "No connectivity information available.\n\n"
                    "The schematic may be empty, or the netlist has not been built yet - "
                    "try again after the editor has finished loading the sheet.\n" );
    }

    out += wxT( "POWER RAILS  (computed from the schematic, no AI)\n" );
    out += wxT( "================================================\n\n" );

    if( aResult.rails.empty() )
    {
        out += wxT( "No power rails found. Nothing on this schematic carries a power pin.\n\n" );
    }

    for( const RAIL& rail : aResult.rails )
    {
        out += wxString::Format( wxT( "%-16s %s\n" ), ShortNetName( rail.name ),
                                 rail.isGround ? wxT( "(ground)" ) : wxT( "" ) );

        out += wxString::Format( wxT( "    pins        : %zu\n" ), rail.pins.size() );

        if( !rail.isGround )
        {
            if( !rail.sources.empty() )
            {
                wxString sources;

                for( const PIN_REF& src : rail.sources )
                {
                    sources += ( sources.IsEmpty() ? wxT( "" ) : wxT( ", " ) )
                               + wxString::Format( wxT( "%s pin %s%s" ), src.reference,
                                                   src.pinNumber,
                                                   src.symbolValue.IsEmpty()
                                                           ? wxT( "" )
                                                           : wxT( " (" ) + src.symbolValue
                                                                     + wxT( ")" ) );
                }

                out += wxString::Format( wxT( "    source      : %s\n" ), sources );
            }
            else if( !rail.flags.empty() )
            {
                wxString flagRefs;

                for( const PIN_REF& flag : rail.flags )
                    flagRefs += ( flagRefs.IsEmpty() ? wxT( "" ) : wxT( ", " ) ) + flag.reference;

                out += wxString::Format(
                        wxT( "    source      : none on this schematic - PWR_FLAG only (%s)\n" ),
                        flagRefs );
            }
            else
            {
                out += wxT( "    source      : NONE FOUND\n" );
            }

            out += wxString::Format( wxT( "    multi-pin loads : %d\n" ), rail.icCount );

            if( rail.decouplingCaps.empty() )
            {
                out += wxT( "    capacitors  : none to ground\n" );
            }
            else
            {
                wxString caps;

                for( const wxString& cap : rail.decouplingCaps )
                    caps += ( caps.IsEmpty() ? wxT( "" ) : wxT( ", " ) ) + cap;

                out += wxString::Format( wxT( "    capacitors  : %s\n" ), caps );
            }
        }

        out += wxT( "\n" );
    }

    out += wxT( "\nSTRUCTURAL FINDINGS\n" );
    out += wxT( "===================\n\n" );

    if( aResult.findings.empty() )
    {
        out += wxT( "Nothing structural to report: every rail has a source, and every rail "
                    "feeding a multi-pin part has a capacitor to ground.\n" );
    }
    else
    {
        for( const FINDING& f : aResult.findings )
            out += wxString::Format( wxT( "[%s] %s\n" ), SeverityLabel( f.severity ), f.message );
    }

    out += wxT( "\nThese are structural checks only. They say nothing about whether a rail "
                "can supply enough current - that needs datasheets and an operating point, "
                "neither of which is in the schematic.\n" );

    return out;
}


wxString POWER_ANALYZER::FormatForAI( const RESULT& aResult )
{
    wxString out;

    out += wxT( "POWER STRUCTURE, already computed from the schematic's connection graph. "
                "These facts are exact - do not recompute, contradict or re-derive them.\n\n" );

    for( const RAIL& rail : aResult.rails )
    {
        out += wxString::Format( wxT( "RAIL %s%s: %zu pins" ), ShortNetName( rail.name ),
                                 rail.isGround ? wxT( " (ground)" ) : wxT( "" ),
                                 rail.pins.size() );

        if( !rail.isGround )
        {
            wxString sources;

            for( const PIN_REF& src : rail.sources )
                sources += ( sources.IsEmpty() ? wxT( "" ) : wxT( "/" ) ) + src.reference;

            if( sources.IsEmpty() )
                sources = rail.flags.empty() ? wxT( "NONE" ) : wxT( "PWR_FLAG only" );

            out += wxString::Format( wxT( ", source %s, %d multi-pin load(s), %zu cap(s) to ground" ),
                                     sources, rail.icCount, rail.decouplingCaps.size() );
        }

        out += wxT( "\n" );
    }

    out += wxT( "\nFINDINGS ALREADY IDENTIFIED:\n" );

    if( aResult.findings.empty() )
        out += wxT( "- none\n" );

    for( const FINDING& f : aResult.findings )
        out += wxString::Format( wxT( "- [%s] %s\n" ), SeverityLabel( f.severity ), f.message );

    return out;
}
