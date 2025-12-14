#!/usr/bin/env python3
"""
Add necessary includes to sch_edit_frame.cpp for synthwave UI theming
"""
import os

path = os.path.join(os.path.dirname(__file__), 'kicad-source', 'eeschema', 'sch_edit_frame.cpp')

with open(path, 'r', encoding='utf-8') as f:
    content = f.read()

# Check if includes are already added
if '#include <wx/propgrid/propgrid.h>' in content:
    print('Includes already added!')
    exit(0)

# Find the location to add includes (after wx/debug.h)
marker = '#include <wx/debug.h>'
idx = content.find(marker)
if idx == -1:
    print('ERROR: Could not find marker')
    exit(1)

# Find the end of that line
end_of_line = content.find('\n', idx)
if end_of_line == -1:
    print('ERROR: Could not find end of line')
    exit(1)

# The new includes to add
new_includes = '''
#include <wx/propgrid/propgrid.h>
#include <wx/treectrl.h>
#include <wx/aui/aui.h>'''

# Insert the includes
new_content = content[:end_of_line+1] + new_includes + content[end_of_line+1:]

with open(path, 'w', encoding='utf-8') as f:
    f.write(new_content)

print('Includes added successfully!')
