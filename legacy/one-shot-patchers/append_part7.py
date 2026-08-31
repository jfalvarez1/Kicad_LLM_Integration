#!/usr/bin/env python3
content = '''

void DIALOG_ASK_GEMINI::OnQuickQuestion( wxCommandEvent& aEvent )
{
    wxString question;
    int id = aEvent.GetId();

    if( id == m_btnAnalyze->GetId() )
        question = wxT( "Looking at this schematic image and the component list, please analyze this circuit. What is its purpose? Identify the main functional blocks. Are there any potential issues, missing components, or design concerns?" );
    else if( id == m_btnSuggest->GetId() )
        question = wxT( "Based on this schematic image and component information, what improvements or optimizations would you suggest? Consider: component selection, missing protection circuits, layout considerations, and best practices for reliability." );
    else if( id == m_btnExplain->GetId() )
        question = wxT( "Looking at this schematic image, please explain what each component does and how they work together. Trace the signal flow and explain the circuit operation step by step." );

    m_questionInput->SetValue( question );
    wxCommandEvent evt;
    OnAskButtonClick( evt );
}

void DIALOG_ASK_GEMINI::OnAskButtonClick( wxCommandEvent& aEvent )
{
    wxString question = m_questionInput->GetValue().Trim();
    if( question.IsEmpty() )
    {
        wxMessageBox( wxT( "Please enter a question." ), wxT( "Ask Gemini" ), wxOK | wxICON_INFORMATION, this );
        return;
    }

    m_responseOutput->SetValue( wxT( ">> CAPTURING SCHEMATIC IMAGE...\n" ) );
    m_askButton->SetEnabled( false );
    wxYield();

    wxString imageBase64 = CaptureSchematicImage();

    m_responseOutput->SetValue( wxT( ">> TRANSMITTING TO GEMINI AI...\n\n[STANDBY FOR RESPONSE]" ) );
    wxYield();

    wxString response = QueryGeminiWithImage( question, imageBase64 );
    m_responseOutput->SetValue( response );
    m_askButton->SetEnabled( true );
}

void DIALOG_ASK_GEMINI::OnCloseButtonClick( wxCommandEvent& aEvent )
{
    EndModal( wxID_CLOSE );
}
'''
import os
path = os.path.join(os.path.dirname(__file__), 'kicad-source', 'eeschema', 'dialogs', 'dialog_ask_gemini.cpp')
with open(path, 'a') as f:
    f.write(content)
print('Part 7 done')
