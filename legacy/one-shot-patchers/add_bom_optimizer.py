import os

# Add dialog_bom_optimizer.cpp to CMakeLists.txt
cmake_path = r'C:\Users\juanf\Desktop\Claude\Kicad_Chatgpt\kicad-source\eeschema\CMakeLists.txt'

with open(cmake_path, 'r') as f:
    content = f.read()

# Add dialog_bom_optimizer.cpp after dialog_doc_generator.cpp
old = '    dialogs/dialog_doc_generator.cpp\n    dialogs/dialog_bom.cpp'
new = '    dialogs/dialog_doc_generator.cpp\n    dialogs/dialog_bom_optimizer.cpp\n    dialogs/dialog_bom.cpp'

if 'dialog_bom_optimizer.cpp' not in content:
    content = content.replace(old, new)
    with open(cmake_path, 'w') as f:
        f.write(content)
    print('Added dialog_bom_optimizer.cpp to CMakeLists.txt')
else:
    print('dialog_bom_optimizer.cpp already in CMakeLists.txt')

# Update sch_editor_control.cpp to include dialog_bom_optimizer.h and use it
ctrl_cpp_path = r'C:\Users\juanf\Desktop\Claude\Kicad_Chatgpt\kicad-source\eeschema\tools\sch_editor_control.cpp'

with open(ctrl_cpp_path, 'r') as f:
    content = f.read()

# Add include for bom optimizer dialog
if '#include <dialogs/dialog_bom_optimizer.h>' not in content:
    old_include = '#include <dialogs/dialog_doc_generator.h>'
    new_includes = '''#include <dialogs/dialog_doc_generator.h>
#include <dialogs/dialog_bom_optimizer.h>'''
    content = content.replace(old_include, new_includes)

# Update BomOptimizer handler to use the dialog
old_handler = '''int SCH_EDITOR_CONTROL::BomOptimizer( const TOOL_EVENT& aEvent )
{
    // TODO: Implement BOM Optimizer dialog
    wxMessageBox( wxT( "BOM Optimizer coming soon!" ), wxT( "AI Feature" ), wxOK | wxICON_INFORMATION );
    return 0;
}'''

new_handler = '''int SCH_EDITOR_CONTROL::BomOptimizer( const TOOL_EVENT& aEvent )
{
    SCH_EDIT_FRAME* editFrame = getEditFrame<SCH_EDIT_FRAME>();

    DIALOG_BOM_OPTIMIZER dlg( editFrame );
    dlg.ShowModal();

    return 0;
}'''

if 'DIALOG_BOM_OPTIMIZER' not in content:
    content = content.replace(old_handler, new_handler)

with open(ctrl_cpp_path, 'w') as f:
    f.write(content)
print('Updated sch_editor_control.cpp with BOM Optimizer dialog')

print('Done!')
