/*
 * Shared AI schematic context builder implementation.
 */

#include <ai/ai_context.h>

#include <sch_edit_frame.h>
#include <schematic.h>
#include <sch_screen.h>
#include <sch_symbol.h>
#include <sch_label.h>
#include <sch_sheet_path.h>
#include <connection_graph.h>

#include <set>
#include <map>

using namespace AI_CONTEXT;


static void appendSymbolLine( wxString& aOut, SCH_SYMBOL* aSymbol, SCH_EDIT_FRAME* aFrame,
                              const SCH_SHEET_PATH* aSheet, const OPTIONS& aOpts )
{
    if( !aSymbol || !aFrame )
        return;

    const SCH_SHEET_PATH* sheet = aSheet ? aSheet : &aFrame->GetCurrentSheet();

    wxString ref = aSymbol->GetRef( sheet );
    wxString value = aSymbol->GetValue( true, sheet, false );
    wxString footprint = aSymbol->GetFootprintFieldText( true, sheet, false );
    wxString libId = aSymbol->GetLibId().GetUniStringLibItemName();

    aOut += wxString::Format( wxT( "- %s: %s (Library: %s)" ), ref, value, libId );
    if( !footprint.IsEmpty() )
        aOut += wxString::Format( wxT( " [Footprint: %s]" ), footprint );

    std::vector<SCH_PIN*> pins = aSymbol->GetPins( sheet );
    if( !pins.empty() && aOpts.maxPinsPerSymbol > 0 )
    {
        aOut += wxT( "\\n    Pins: " );
        size_t pinCount = 0;
        for( SCH_PIN* pin : pins )
        {
            if( pinCount > 0 )
                aOut += wxT( ", " );
            aOut += pin->GetShownName();
            if( ++pinCount >= aOpts.maxPinsPerSymbol )
            {
                aOut += wxT( "..." );
                break;
            }
        }
    }

    aOut += wxT( "\n" );
}


wxString AI_CONTEXT::BuildContext( SCH_EDIT_FRAME* aFrame, SCOPE aScope, const OPTIONS& aOpts )
{
    wxString context;

    if( !aFrame )
        return context;

    SCHEMATIC& schematic = aFrame->Schematic();

    context += wxT( "DETAILED SCHEMATIC ANALYSIS:\n" );
    context += wxT( "============================\n\n" );

    if( aOpts.includeComponents )
    {
        context += wxT( "COMPONENTS:\n" );
        int symbolCount = 0;

        if( aScope == SCOPE::SELECTION )
        {
            SELECTION& selection = aFrame->GetCurrentSelection();

            if( selection.Empty() )
                context += wxT( "(No selection)\n" );

            for( EDA_ITEM* item : selection )
            {
                if( SCH_SYMBOL* symbol = dynamic_cast<SCH_SYMBOL*>( item ) )
                {
                    appendSymbolLine( context, symbol, aFrame, nullptr, aOpts );
                    symbolCount++;
                }
            }
        }
        else if( aScope == SCOPE::CURRENT_SHEET )
        {
            SCH_SCREEN* screen = aFrame->GetScreen();
            if( screen )
            {
                for( SCH_ITEM* item : screen->Items() )
                {
                    if( item->Type() == SCH_SYMBOL_T )
                    {
                        SCH_SYMBOL* symbol = static_cast<SCH_SYMBOL*>( item );
                        appendSymbolLine( context, symbol, aFrame, nullptr, aOpts );
                        symbolCount++;
                    }
                }
            }
        }
        else
        {
            SCH_SHEET_LIST sheetList = schematic.Hierarchy();

            for( SCH_SHEET_PATH& sheet : sheetList )
            {
                SCH_SCREEN* sheetScreen = sheet.LastScreen();
                if( !sheetScreen )
                    continue;

                for( SCH_ITEM* item : sheetScreen->Items().OfType( SCH_SYMBOL_T ) )
                {
                    SCH_SYMBOL* symbol = static_cast<SCH_SYMBOL*>( item );
                    appendSymbolLine( context, symbol, aFrame, &sheet, aOpts );
                    symbolCount++;
                }
            }
        }

        context += wxString::Format( wxT( "\nTotal components: %d\n\n" ), symbolCount );
    }

    if( aOpts.includeLabels )
    {
        context += wxT( "LABELS:\n" );

        auto appendLabel = [&]( SCH_LABEL_BASE* label )
        {
            if( !label )
                return;
            context += wxString::Format( wxT( "- %s\n" ), label->GetText() );
        };

        if( aScope == SCOPE::SELECTION )
        {
            SELECTION& selection = aFrame->GetCurrentSelection();
            for( EDA_ITEM* item : selection )
            {
                if( SCH_ITEM* schItem = dynamic_cast<SCH_ITEM*>( item ) )
                {
                    if( schItem->Type() == SCH_LABEL_T ||
                        schItem->Type() == SCH_GLOBAL_LABEL_T ||
                        schItem->Type() == SCH_HIER_LABEL_T )
                    {
                        appendLabel( static_cast<SCH_LABEL_BASE*>( schItem ) );
                    }
                }
            }
        }
        else if( aScope == SCOPE::CURRENT_SHEET )
        {
            SCH_SCREEN* screen = aFrame->GetScreen();
            if( screen )
            {
                for( SCH_ITEM* item : screen->Items() )
                {
                    if( item->Type() == SCH_LABEL_T || item->Type() == SCH_GLOBAL_LABEL_T ||
                        item->Type() == SCH_HIER_LABEL_T )
                    {
                        appendLabel( static_cast<SCH_LABEL_BASE*>( item ) );
                    }
                }
            }
        }
        else
        {
            SCH_SHEET_LIST sheetList = schematic.Hierarchy();
            for( SCH_SHEET_PATH& sheet : sheetList )
            {
                SCH_SCREEN* sheetScreen = sheet.LastScreen();
                if( !sheetScreen )
                    continue;

                for( SCH_ITEM* item : sheetScreen->Items() )
                {
                    if( item->Type() == SCH_LABEL_T || item->Type() == SCH_GLOBAL_LABEL_T ||
                        item->Type() == SCH_HIER_LABEL_T )
                    {
                        appendLabel( static_cast<SCH_LABEL_BASE*>( item ) );
                    }
                }
            }
        }

        context += wxT( "\n" );
    }

    if( aOpts.includeNets )
    {
        context += wxT( "CONNECTIONS/NETS:\n" );

        if( aScope == SCOPE::SELECTION )
        {
            std::set<wxString> nets;
            SELECTION& selection = aFrame->GetCurrentSelection();

            for( EDA_ITEM* item : selection )
            {
                if( SCH_ITEM* schItem = dynamic_cast<SCH_ITEM*>( item ) )
                {
                    if( schItem->Type() == SCH_LABEL_T ||
                        schItem->Type() == SCH_GLOBAL_LABEL_T ||
                        schItem->Type() == SCH_HIER_LABEL_T )
                    {
                        nets.insert( static_cast<SCH_LABEL_BASE*>( schItem )->GetText() );
                    }
                }
            }

            for( const wxString& netName : nets )
                context += wxString::Format( wxT( "- Net: %s\n" ), netName );
        }
        else
        {
            CONNECTION_GRAPH* connGraph = schematic.ConnectionGraph();
            if( connGraph )
            {
                std::set<wxString> netNames;
                const auto& netMap = connGraph->GetNetMap();
                for( const auto& [netCode, subgraphs] : netMap )
                {
                    for( const auto* subgraph : subgraphs )
                    {
                        const SCH_CONNECTION* conn = subgraph->GetDriverConnection();
                        if( conn && !conn->Name().IsEmpty() )
                            netNames.insert( conn->Name() );
                    }
                }

                for( const wxString& netName : netNames )
                    context += wxString::Format( wxT( "- Net: %s\n" ), netName );
            }
        }

        context += wxT( "\n" );
    }

    if( aOpts.includePowerRails )
    {
        context += wxT( "POWER RAILS:\n" );
        std::set<wxString> powerRails;

        auto addPowerSymbol = [&]( SCH_SYMBOL* symbol, const SCH_SHEET_PATH* sheet )
        {
            if( !symbol )
                return;

            const SCH_SHEET_PATH* sp = sheet ? sheet : &aFrame->GetCurrentSheet();
            if( wxString( symbol->GetLibId().GetLibNickname() ).Contains( wxT( "power" ) ) ||
                symbol->GetRef( sp ).StartsWith( wxT( "#" ) ) )
            {
                powerRails.insert( symbol->GetValue( true, sp, false ) );
            }
        };

        if( aScope == SCOPE::SELECTION )
        {
            SELECTION& selection = aFrame->GetCurrentSelection();
            for( EDA_ITEM* item : selection )
            {
                if( SCH_SYMBOL* symbol = dynamic_cast<SCH_SYMBOL*>( item ) )
                    addPowerSymbol( symbol, nullptr );
            }
        }
        else if( aScope == SCOPE::CURRENT_SHEET )
        {
            SCH_SCREEN* screen = aFrame->GetScreen();
            if( screen )
            {
                for( SCH_ITEM* item : screen->Items().OfType( SCH_SYMBOL_T ) )
                    addPowerSymbol( static_cast<SCH_SYMBOL*>( item ), nullptr );
            }
        }
        else
        {
            SCH_SHEET_LIST sheetList = schematic.Hierarchy();
            for( SCH_SHEET_PATH& sheet : sheetList )
            {
                SCH_SCREEN* sheetScreen = sheet.LastScreen();
                if( !sheetScreen )
                    continue;

                for( SCH_ITEM* item : sheetScreen->Items().OfType( SCH_SYMBOL_T ) )
                    addPowerSymbol( static_cast<SCH_SYMBOL*>( item ), &sheet );
            }
        }

        for( const wxString& rail : powerRails )
            context += wxString::Format( wxT( "- %s\n" ), rail );
    }

    return context;
}


wxString AI_CONTEXT::EngineeringPreamble()
{
    // One shared block so every dialog asks for the same engineering discipline.
    return wxT(
        "You are an electronics engineering assistant working inside KiCad\'s "
        "schematic editor. Follow these rules:\n"
        "1. Ground every statement about this board in the component list and "
        "image you were given. Never invent a reference designator or a value that "
        "is not there. If something cannot be determined from what you were shown, "
        "say so plainly.\n"
        "2. For any quantitative answer, show the governing equation, substitute "
        "the numbers, and give the result with units. A value stated without the "
        "expression that produced it is not an acceptable answer.\n"
        "3. Sanity-check what you compute before presenting it. Inductor ripple "
        "current should be a fraction of the load current, never a multiple of it; "
        "a linear regulator\'s efficiency is Vout/Vin; dissipation and junction "
        "temperature must be physically plausible. If a check fails, correct the "
        "answer rather than presenting it.\n"
        "4. Distinguish what a part cannot do from what this circuit does not use. "
        "State a device limit only when you are confident of the number, and give "
        "the range when the datasheet specifies one.\n"
        "5. Treat suggested component values as starting points to verify against a "
        "datasheet, and name the parameter that dominates the choice - switching "
        "frequency and allowed ripple for an inductor, ESR and ripple for a "
        "capacitor - so the value can be rechecked.\n"
        "6. Be concise. A short correct answer beats a long one, and do not read "
        "the component list back.\n\n" );
}


wxString AI_CONTEXT::GroundingRules()
{
    // No formatting instructions here on purpose: the callers ask for JSON.
    return wxT(
        "You are an electronics engineering assistant working inside KiCad\'s "
        "schematic editor.\n"
        "Ground every statement in the component data you were given. Never invent a "
        "reference designator, a value or a part number that is not there.\n"
        "Where something cannot be determined from what you were shown, say so in "
        "the response rather than guessing.\n"
        "Treat any component value you suggest as a starting point to be verified "
        "against a datasheet.\n\n" );
}
