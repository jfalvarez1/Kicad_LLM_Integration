#!/usr/bin/env python3
import os

cpp_path = 'kicad-source/eeschema/dialogs/dialog_power_analysis.cpp'
with open(cpp_path, 'r') as f:
    content = f.read()

# Add new functions before the closing of file (after OnCloseClick)
new_functions = '''

double DIALOG_POWER_ANALYSIS::EstimateComponentPower( const wxString& aRef, const wxString& aValue,
                                                       const wxString& aLibName )
{
    // Heuristic power estimation based on component type and value
    double power = 0.0;
    wxString ref = aRef.Upper();
    wxString value = aValue.Upper();
    wxString lib = aLibName.Upper();

    // Resistors: P = V^2/R (assume 5V typical, or calculate from value)
    if( ref.StartsWith( wxT( "R" ) ) )
    {
        double resistance = 0.0;
        wxString numPart = aValue;
        numPart.Replace( wxT( "K" ), wxT( "E3" ) );
        numPart.Replace( wxT( "M" ), wxT( "E6" ) );
        numPart.Replace( wxT( "k" ), wxT( "E3" ) );
        numPart.Replace( wxT( "m" ), wxT( "E-3" ) );
        numPart.Replace( wxT( "OHM" ), wxT( "" ) );
        numPart.Replace( wxT( "ohm" ), wxT( "" ) );
        numPart.ToDouble( &resistance );

        if( resistance > 0 )
        {
            // Assume 5V across resistor (conservative estimate for power calculation)
            power = 25.0 / resistance;  // P = V^2/R with V=5
            if( power > 0.5 ) power = 0.5;  // Cap at 0.5W for resistors (typical)
        }
    }
    // LEDs: typically 10-20mA at 2-3V
    else if( ref.StartsWith( wxT( "D" ) ) && ( lib.Contains( wxT( "LED" ) ) || value.Contains( wxT( "LED" ) ) ) )
    {
        power = 0.06;  // ~20mA * 3V = 60mW typical
    }
    // Diodes: low power unless rectifier
    else if( ref.StartsWith( wxT( "D" ) ) )
    {
        power = 0.01;  // 10mW typical for signal diodes
    }
    // Capacitors: minimal power (ESR losses)
    else if( ref.StartsWith( wxT( "C" ) ) )
    {
        power = 0.001;  // 1mW ESR loss estimate
    }
    // Inductors: DCR losses
    else if( ref.StartsWith( wxT( "L" ) ) )
    {
        power = 0.01;  // 10mW DCR loss estimate
    }
    // Transistors (MOSFET, BJT)
    else if( ref.StartsWith( wxT( "Q" ) ) )
    {
        if( lib.Contains( wxT( "MOSFET" ) ) || lib.Contains( wxT( "FET" ) ) )
            power = 0.1;  // 100mW for small signal FETs
        else
            power = 0.05;  // 50mW for small signal BJTs
    }
    // ICs/Microcontrollers
    else if( ref.StartsWith( wxT( "U" ) ) )
    {
        if( lib.Contains( wxT( "MCU" ) ) || lib.Contains( wxT( "STM" ) ) ||
            lib.Contains( wxT( "ATMEGA" ) ) || lib.Contains( wxT( "PIC" ) ) ||
            lib.Contains( wxT( "ESP" ) ) || lib.Contains( wxT( "ARM" ) ) )
        {
            power = 0.1;  // 100mW typical for MCU
        }
        else if( lib.Contains( wxT( "OPAMP" ) ) || lib.Contains( wxT( "OP-AMP" ) ) ||
                 lib.Contains( wxT( "LM" ) ) || lib.Contains( wxT( "TL" ) ) )
        {
            power = 0.015;  // 15mW typical for op-amps
        }
        else if( lib.Contains( wxT( "REG" ) ) || lib.Contains( wxT( "7805" ) ) ||
                 lib.Contains( wxT( "LDO" ) ) || lib.Contains( wxT( "1117" ) ) )
        {
            power = 0.25;  // 250mW for voltage regulators (depends on load)
        }
        else if( lib.Contains( wxT( "74" ) ) )  // 74 series logic
        {
            power = 0.02;  // 20mW for logic ICs
        }
        else
        {
            power = 0.05;  // 50mW default for unknown ICs
        }
    }
    // Crystals/Oscillators
    else if( ref.StartsWith( wxT( "Y" ) ) || ref.StartsWith( wxT( "X" ) ) )
    {
        power = 0.01;  // 10mW
    }
    // Connectors, switches - negligible
    else if( ref.StartsWith( wxT( "J" ) ) || ref.StartsWith( wxT( "SW" ) ) ||
             ref.StartsWith( wxT( "P" ) ) )
    {
        power = 0.0;
    }
    else
    {
        power = 0.01;  // 10mW default
    }

    return power;
}

void DIALOG_POWER_ANALYSIS::PopulateComponentList()
{
    m_componentList->DeleteAllItems();
    m_componentPowers.clear();

    if( !m_parent )
        return;

    SCHEMATIC& schematic = m_parent->Schematic();
    SCH_SHEET_LIST sheetList = schematic.Hierarchy();

    int idx = 0;
    for( SCH_SHEET_PATH& sheet : sheetList )
    {
        for( SCH_ITEM* item : sheet.LastScreen()->Items().OfType( SCH_SYMBOL_T ) )
        {
            SCH_SYMBOL* symbol = static_cast<SCH_SYMBOL*>( item );

            // Skip power symbols
            if( symbol->GetLibId().GetLibNickname().wx_str().Contains( wxT( "power" ) ) )
                continue;

            wxString ref = symbol->GetRef( &sheet );
            wxString value = symbol->GetValue( true, &sheet, false );
            wxString lib = symbol->GetLibId().GetLibItemName().wx_str();

            // Estimate power
            double power = EstimateComponentPower( ref, value, lib );
            m_componentPowers[ref] = power;

            // Determine voltage (heuristic)
            wxString voltage = wxT( "5V" );  // Default assumption
            if( lib.Contains( wxT( "3.3" ) ) || lib.Contains( wxT( "3V3" ) ) )
                voltage = wxT( "3.3V" );
            else if( lib.Contains( wxT( "1.8" ) ) || lib.Contains( wxT( "1V8" ) ) )
                voltage = wxT( "1.8V" );

            // Calculate current from power and voltage
            double voltageVal = 5.0;
            if( voltage == wxT( "3.3V" ) ) voltageVal = 3.3;
            else if( voltage == wxT( "1.8V" ) ) voltageVal = 1.8;
            double current = ( voltageVal > 0 ) ? ( power / voltageVal ) * 1000.0 : 0.0;  // mA

            long item_idx = m_componentList->InsertItem( idx, ref );
            m_componentList->SetItem( item_idx, 1, value );
            m_componentList->SetItem( item_idx, 2, lib );
            m_componentList->SetItem( item_idx, 3, voltage );
            m_componentList->SetItem( item_idx, 4, wxString::Format( wxT( "%.1f mA" ), current ) );
            m_componentList->SetItem( item_idx, 5, wxString::Format( wxT( "%.3f" ), power ) );
            idx++;
        }
    }
}

void DIALOG_POWER_ANALYSIS::CalculatePowerEstimates()
{
    m_totalSystemPower = 0.0;

    // Sum all component powers
    for( auto& pair : m_componentPowers )
    {
        m_totalSystemPower += pair.second;
    }

    // Update display
    m_totalPowerLabel->SetLabel( wxString::Format( wxT( "TOTAL SYSTEM POWER: %.3f W (%.1f mW)" ),
                                                    m_totalSystemPower,
                                                    m_totalSystemPower * 1000.0 ) );

    // Update rail power estimates (based on component distribution)
    int railCount = m_railList->GetItemCount();
    for( int i = 0; i < railCount; i++ )
    {
        wxString railName = m_railList->GetItemText( i, 0 );
        wxString voltageStr = m_railList->GetItemText( i, 1 );
        int compCount = 0;
        m_railList->GetItemText( i, 2 ).ToInt( &compCount );

        // Estimate power for this rail (proportional to component count)
        double railPower = ( compCount > 0 && railCount > 0 ) ?
                           m_totalSystemPower * ( (double)compCount / railCount ) : 0.0;

        // Get voltage value
        double voltage = 5.0;
        if( voltageStr.Contains( wxT( "3.3" ) ) ) voltage = 3.3;
        else if( voltageStr.Contains( wxT( "12" ) ) ) voltage = 12.0;
        else if( voltageStr.Contains( wxT( "1.8" ) ) ) voltage = 1.8;
        else if( voltageStr == wxT( "0V" ) ) voltage = 0.0;

        // Calculate current for rail
        double current = ( voltage > 0 ) ? ( railPower / voltage ) * 1000.0 : 0.0;  // mA

        m_railList->SetItem( i, 3, wxString::Format( wxT( "%.1f mA" ), current ) );
        m_railList->SetItem( i, 4, wxString::Format( wxT( "%.3f W" ), railPower ) );
        m_railList->SetItem( i, 5, ( railPower < 1.0 ) ? wxT( "OK" ) : wxT( "CHECK" ) );
    }

    // Update summary with total
    m_summaryLabel->SetLabel( wxString::Format(
        wxT( "Detected %d rails | %zu components | Total: %.3f W" ),
        railCount, m_componentPowers.size(), m_totalSystemPower ) );
}
'''

# Find the end of OnCloseClick and append new functions
old_close = '''void DIALOG_POWER_ANALYSIS::OnCloseClick( wxCommandEvent& aEvent )
{
    EndModal( wxID_CLOSE );
}'''

if old_close in content:
    content = content.replace(old_close, old_close + new_functions)
    with open(cpp_path, 'w') as f:
        f.write(content)
    print('CPP file updated - new functions added')
else:
    print('Could not find OnCloseClick function')
