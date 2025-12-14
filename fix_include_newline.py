#!/usr/bin/env python3
"""
Fix the missing newline in the includes
"""
import os

path = os.path.join(os.path.dirname(__file__), 'kicad-source', 'eeschema', 'sch_edit_frame.cpp')

with open(path, 'r', encoding='utf-8') as f:
    content = f.read()

# Fix the concatenated include lines
old = '#include <wx/aui/aui.h>#include <widgets/panel_sch_selection_filter.h>'
new = '#include <wx/aui/aui.h>\n#include <widgets/panel_sch_selection_filter.h>'

if old in content:
    content = content.replace(old, new)
    with open(path, 'w', encoding='utf-8') as f:
        f.write(content)
    print('Fixed missing newline!')
else:
    print('Pattern not found - may already be fixed or different')
