import os

# Add handler functions to sch_editor_control.cpp
ctrl_cpp_path = r'C:\Users\juanf\Desktop\Claude\Kicad_Chatgpt\kicad-source\eeschema\tools\sch_editor_control.cpp'

with open(ctrl_cpp_path, 'r') as f:
    content = f.read()

# Add include for new dialog
if '#include <dialogs/dialog_doc_generator.h>' not in content:
    old_include = '#include <dialogs/dialog_ask_gemini.h>'
    new_includes = '''#include <dialogs/dialog_ask_gemini.h>
#include <dialogs/dialog_doc_generator.h>'''
    content = content.replace(old_include, new_includes)

# Add handler functions after AskGemini
old_askgemini = '''int SCH_EDITOR_CONTROL::AskGemini( const TOOL_EVENT& aEvent )
{
    SCH_EDIT_FRAME* editFrame = getEditFrame<SCH_EDIT_FRAME>();

    DIALOG_ASK_GEMINI dlg( editFrame );
    dlg.ShowModal();

    return 0;
}'''

new_handlers = '''int SCH_EDITOR_CONTROL::AskGemini( const TOOL_EVENT& aEvent )
{
    SCH_EDIT_FRAME* editFrame = getEditFrame<SCH_EDIT_FRAME>();

    DIALOG_ASK_GEMINI dlg( editFrame );
    dlg.ShowModal();

    return 0;
}


int SCH_EDITOR_CONTROL::GenerateDocumentation( const TOOL_EVENT& aEvent )
{
    SCH_EDIT_FRAME* editFrame = getEditFrame<SCH_EDIT_FRAME>();

    DIALOG_DOC_GENERATOR dlg( editFrame );
    dlg.ShowModal();

    return 0;
}


int SCH_EDITOR_CONTROL::BomOptimizer( const TOOL_EVENT& aEvent )
{
    // TODO: Implement BOM Optimizer dialog
    wxMessageBox( wxT( "BOM Optimizer coming soon!" ), wxT( "AI Feature" ), wxOK | wxICON_INFORMATION );
    return 0;
}


int SCH_EDITOR_CONTROL::PowerAnalysis( const TOOL_EVENT& aEvent )
{
    // TODO: Implement Power Analysis dialog
    wxMessageBox( wxT( "Power Analysis coming soon!" ), wxT( "AI Feature" ), wxOK | wxICON_INFORMATION );
    return 0;
}


int SCH_EDITOR_CONTROL::DesignReview( const TOOL_EVENT& aEvent )
{
    // TODO: Implement Design Review dialog
    wxMessageBox( wxT( "Design Review coming soon!" ), wxT( "AI Feature" ), wxOK | wxICON_INFORMATION );
    return 0;
}'''

if 'GenerateDocumentation' not in content:
    content = content.replace(old_askgemini, new_handlers)

# Add Go() calls for the new actions
old_go = '    Go( &SCH_EDITOR_CONTROL::AskGemini,              SCH_ACTIONS::askGemini.MakeEvent() );'
new_go = '''    Go( &SCH_EDITOR_CONTROL::AskGemini,              SCH_ACTIONS::askGemini.MakeEvent() );
    Go( &SCH_EDITOR_CONTROL::GenerateDocumentation,  SCH_ACTIONS::generateDocumentation.MakeEvent() );
    Go( &SCH_EDITOR_CONTROL::BomOptimizer,           SCH_ACTIONS::bomOptimizer.MakeEvent() );
    Go( &SCH_EDITOR_CONTROL::PowerAnalysis,          SCH_ACTIONS::powerAnalysis.MakeEvent() );
    Go( &SCH_EDITOR_CONTROL::DesignReview,           SCH_ACTIONS::designReview.MakeEvent() );'''

if 'GenerateDocumentation' not in content or 'GenerateDocumentation.MakeEvent' not in content:
    content = content.replace(old_go, new_go)

with open(ctrl_cpp_path, 'w') as f:
    f.write(content)
print('Updated sch_editor_control.cpp with handler functions')

# Add function declarations to sch_editor_control.h
ctrl_h_path = r'C:\Users\juanf\Desktop\Claude\Kicad_Chatgpt\kicad-source\eeschema\tools\sch_editor_control.h'

with open(ctrl_h_path, 'r') as f:
    content = f.read()

old_decl = '''    /// LLM AI Assistant
    int AskGemini( const TOOL_EVENT& aEvent );'''

new_decl = '''    /// LLM AI Assistant
    int AskGemini( const TOOL_EVENT& aEvent );
    int GenerateDocumentation( const TOOL_EVENT& aEvent );
    int BomOptimizer( const TOOL_EVENT& aEvent );
    int PowerAnalysis( const TOOL_EVENT& aEvent );
    int DesignReview( const TOOL_EVENT& aEvent );'''

if 'GenerateDocumentation' not in content:
    content = content.replace(old_decl, new_decl)
    with open(ctrl_h_path, 'w') as f:
        f.write(content)
    print('Updated sch_editor_control.h with function declarations')
else:
    print('sch_editor_control.h already has declarations')

print('Done adding handler functions!')
