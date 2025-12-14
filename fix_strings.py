#!/usr/bin/env python3
import os

path = os.path.join(os.path.dirname(__file__), 'kicad-source', 'eeschema', 'dialogs', 'dialog_ask_gemini.cpp')

with open(path, 'r', encoding='utf-8') as f:
    content = f.read()

# Specific replacements for multiline strings
replacements = [
    # Line 432-433
    ('context += wxT( "\n" );', 'context += wxT( "\\n" );'),
    # Line 438-442
    ('context += wxString::Format( wxT( "\nTotal components: %d\n\nLABELS:\n" ), symbolCount );',
     'context += wxString::Format( wxT( "\\nTotal components: %d\\n\\nLABELS:\\n" ), symbolCount );'),
    # Line 452-453
    ('context += wxString::Format( wxT( "- %s (%s)\n" ), label->GetText(), labelType );',
     'context += wxString::Format( wxT( "- %s (%s)\\n" ), label->GetText(), labelType );'),
    # Line 457-459
    ('context += wxT( "\nCONNECTIONS/NETS:\n" );',
     'context += wxT( "\\nCONNECTIONS/NETS:\\n" );'),
    # Line 474-475
    ('context += wxString::Format( wxT( "- Net: %s\n" ), netName );',
     'context += wxString::Format( wxT( "- Net: %s\\n" ), netName );'),
    # Line 478-480
    ('context += wxT( "\nPOWER RAILS:\n" );',
     'context += wxT( "\\nPOWER RAILS:\\n" );'),
    # Line 489-490
    ('context += wxString::Format( wxT( "- %s\n" ),',
     'context += wxString::Format( wxT( "- %s\\n" ),'),
    # Line 525-526
    ('m_responseOutput->SetValue( wxT( ">> CAPTURING SCHEMATIC IMAGE...\n" ) );',
     'm_responseOutput->SetValue( wxT( ">> CAPTURING SCHEMATIC IMAGE...\\n" ) );'),
    # Line 532-534
    ('m_responseOutput->SetValue( wxT( ">> TRANSMITTING TO GEMINI AI...\n\n[STANDBY FOR RESPONSE]" ) );',
     'm_responseOutput->SetValue( wxT( ">> TRANSMITTING TO GEMINI AI...\\n\\n[STANDBY FOR RESPONSE]" ) );'),
    # Line 553-555
    ('fullPrompt += wxT( "I am showing you an image of my schematic along with detailed component information.\n\n" );',
     'fullPrompt += wxT( "I am showing you an image of my schematic along with detailed component information.\\n\\n" );'),
    # Line 556-558
    ('fullPrompt += wxT( "Please analyze the schematic IMAGE I am providing along with this text context:\n\n" );',
     'fullPrompt += wxT( "Please analyze the schematic IMAGE I am providing along with this text context:\\n\\n" );'),
    # Line 560-563
    ('fullPrompt += wxT( "\n\nUSER QUESTION:\n" );',
     'fullPrompt += wxT( "\\n\\nUSER QUESTION:\\n" );'),
    # Line 565-567
    ('fullPrompt += wxT( "\n\nPlease provide a detailed, helpful response based on what you see in the schematic image and the component information provided." );',
     'fullPrompt += wxT( "\\n\\nPlease provide a detailed, helpful response based on what you see in the schematic image and the component information provided." );'),
    # Line 639-642
    ('return wxString::Format( wxT( "Error parsing response: %s\n\nRaw response:\n%s" ), e.what(), responseStr );',
     'return wxString::Format( wxT( "Error parsing response: %s\\n\\nRaw response:\\n%s" ), e.what(), responseStr );'),
]

for old, new in replacements:
    content = content.replace(old, new)

with open(path, 'w', encoding='utf-8') as f:
    f.write(content)

print('Fixed multiline strings!')
