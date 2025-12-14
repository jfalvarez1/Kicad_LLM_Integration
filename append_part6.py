#!/usr/bin/env python3
content = '''

wxString DIALOG_ASK_GEMINI::GetSchematicContext()
{
    wxString context;
    SCHEMATIC& schematic = m_parent->Schematic();
    SCH_SCREEN* screen = m_parent->GetScreen();

    if( !screen ) return wxT( "No schematic loaded." );

    context += wxT( "DETAILED SCHEMATIC ANALYSIS:\n============================\n\nCOMPONENTS:\n" );
    int symbolCount = 0;

    for( SCH_ITEM* item : screen->Items() )
    {
        if( item->Type() == SCH_SYMBOL_T )
        {
            SCH_SYMBOL* symbol = static_cast<SCH_SYMBOL*>( item );
            wxString ref = symbol->GetRef( &m_parent->GetCurrentSheet() );
            wxString value = symbol->GetValue( true, &m_parent->GetCurrentSheet(), false );
            wxString footprint = symbol->GetFootprintFieldText( true, &m_parent->GetCurrentSheet(), false );
            wxString libId = symbol->GetLibId().GetUniStringLibItemName();

            context += wxString::Format( wxT( "- %s: %s (Library: %s)" ), ref, value, libId );
            if( !footprint.IsEmpty() ) context += wxString::Format( wxT( " [Footprint: %s]" ), footprint );

            std::vector<SCH_PIN*> pins = symbol->GetPins( &m_parent->GetCurrentSheet() );
            if( !pins.empty() )
            {
                context += wxT( "\n    Pins: " );
                int pinCount = 0;
                for( SCH_PIN* pin : pins )
                {
                    if( pinCount > 0 ) context += wxT( ", " );
                    context += pin->GetShownName();
                    if( pinCount++ >= 5 ) { context += wxT( "..." ); break; }
                }
            }
            context += wxT( "\n" );
            symbolCount++;
        }
    }

    context += wxString::Format( wxT( "\nTotal components: %d\n\nLABELS:\n" ), symbolCount );
    for( SCH_ITEM* item : screen->Items() )
    {
        if( item->Type() == SCH_LABEL_T || item->Type() == SCH_GLOBAL_LABEL_T || item->Type() == SCH_HIER_LABEL_T )
        {
            SCH_LABEL_BASE* label = static_cast<SCH_LABEL_BASE*>( item );
            wxString labelType;
            if( item->Type() == SCH_GLOBAL_LABEL_T ) labelType = wxT( "Global" );
            else if( item->Type() == SCH_HIER_LABEL_T ) labelType = wxT( "Hierarchical" );
            else labelType = wxT( "Local" );
            context += wxString::Format( wxT( "- %s (%s)\n" ), label->GetText(), labelType );
        }
    }

    context += wxT( "\nCONNECTIONS/NETS:\n" );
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
                if( conn && !conn->Name().IsEmpty() ) netNames.insert( conn->Name() );
            }
        }
        for( const wxString& netName : netNames )
            context += wxString::Format( wxT( "- Net: %s\n" ), netName );
    }

    context += wxT( "\nPOWER RAILS:\n" );
    for( SCH_ITEM* item : screen->Items() )
    {
        if( item->Type() == SCH_SYMBOL_T )
        {
            SCH_SYMBOL* symbol = static_cast<SCH_SYMBOL*>( item );
            if( wxString( symbol->GetLibId().GetLibNickname() ).Contains( wxT( "power" ) ) ||
                symbol->GetRef( &m_parent->GetCurrentSheet() ).StartsWith( wxT( "#" ) ) )
            {
                context += wxString::Format( wxT( "- %s\n" ),
                    symbol->GetValue( true, &m_parent->GetCurrentSheet(), false ) );
            }
        }
    }
    return context;
}
'''
import os
path = os.path.join(os.path.dirname(__file__), 'kicad-source', 'eeschema', 'dialogs', 'dialog_ask_gemini.cpp')
with open(path, 'a') as f:
    f.write(content)
print('Part 6 done')
