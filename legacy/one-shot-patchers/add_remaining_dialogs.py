import os

# Add remaining dialog files to CMakeLists.txt
cmake_path = r'C:\Users\juanf\Desktop\Claude\Kicad_Chatgpt\kicad-source\eeschema\CMakeLists.txt'

with open(cmake_path, 'r') as f:
    content = f.read()

# Add dialog_power_analysis.cpp
if 'dialog_power_analysis.cpp' not in content:
    old = '    dialogs/dialog_bom_optimizer.cpp\n    dialogs/dialog_bom.cpp'
    new = '    dialogs/dialog_bom_optimizer.cpp\n    dialogs/dialog_power_analysis.cpp\n    dialogs/dialog_bom.cpp'
    content = content.replace(old, new)
    print('Added dialog_power_analysis.cpp to CMakeLists.txt')

# Add dialog_design_review.cpp
if 'dialog_design_review.cpp' not in content:
    old = '    dialogs/dialog_power_analysis.cpp\n    dialogs/dialog_bom.cpp'
    new = '    dialogs/dialog_power_analysis.cpp\n    dialogs/dialog_design_review.cpp\n    dialogs/dialog_bom.cpp'
    content = content.replace(old, new)
    print('Added dialog_design_review.cpp to CMakeLists.txt')

with open(cmake_path, 'w') as f:
    f.write(content)

# Update sch_editor_control.cpp with new includes and handlers
ctrl_cpp_path = r'C:\Users\juanf\Desktop\Claude\Kicad_Chatgpt\kicad-source\eeschema\tools\sch_editor_control.cpp'

with open(ctrl_cpp_path, 'r') as f:
    content = f.read()

# Add includes for new dialogs
if '#include <dialogs/dialog_power_analysis.h>' not in content:
    old_include = '#include <dialogs/dialog_bom_optimizer.h>'
    new_includes = '''#include <dialogs/dialog_bom_optimizer.h>
#include <dialogs/dialog_power_analysis.h>
#include <dialogs/dialog_design_review.h>'''
    content = content.replace(old_include, new_includes)
    print('Added new dialog includes')

# Update PowerAnalysis handler
old_power = '''int SCH_EDITOR_CONTROL::PowerAnalysis( const TOOL_EVENT& aEvent )
{
    // TODO: Implement Power Analysis dialog
    wxMessageBox( wxT( "Power Analysis coming soon!" ), wxT( "AI Feature" ), wxOK | wxICON_INFORMATION );
    return 0;
}'''

new_power = '''int SCH_EDITOR_CONTROL::PowerAnalysis( const TOOL_EVENT& aEvent )
{
    SCH_EDIT_FRAME* editFrame = getEditFrame<SCH_EDIT_FRAME>();

    DIALOG_POWER_ANALYSIS dlg( editFrame );
    dlg.ShowModal();

    return 0;
}'''

if 'DIALOG_POWER_ANALYSIS' not in content:
    content = content.replace(old_power, new_power)
    print('Updated PowerAnalysis handler')

# Update DesignReview handler
old_review = '''int SCH_EDITOR_CONTROL::DesignReview( const TOOL_EVENT& aEvent )
{
    // TODO: Implement Design Review dialog
    wxMessageBox( wxT( "Design Review coming soon!" ), wxT( "AI Feature" ), wxOK | wxICON_INFORMATION );
    return 0;
}'''

new_review = '''int SCH_EDITOR_CONTROL::DesignReview( const TOOL_EVENT& aEvent )
{
    SCH_EDIT_FRAME* editFrame = getEditFrame<SCH_EDIT_FRAME>();

    DIALOG_DESIGN_REVIEW dlg( editFrame );
    dlg.ShowModal();

    return 0;
}'''

if 'DIALOG_DESIGN_REVIEW' not in content:
    content = content.replace(old_review, new_review)
    print('Updated DesignReview handler')

with open(ctrl_cpp_path, 'w') as f:
    f.write(content)

print('Done adding all remaining dialogs!')
