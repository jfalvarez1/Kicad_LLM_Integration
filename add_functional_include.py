#!/usr/bin/env python3
"""
Add functional include for std::function
"""
import os

path = os.path.join(os.path.dirname(__file__), 'kicad-source', 'eeschema', 'sch_edit_frame.cpp')

with open(path, 'r', encoding='utf-8') as f:
    content = f.read()

# Check if already added
if '#include <functional>' in content:
    print('functional already included')
    exit(0)

# Add after algorithm include
old = '#include <algorithm>'
new = '#include <algorithm>\n#include <functional>'

if old in content:
    content = content.replace(old, new)
    with open(path, 'w', encoding='utf-8') as f:
        f.write(content)
    print('Added functional include!')
else:
    print('Could not find algorithm include')
