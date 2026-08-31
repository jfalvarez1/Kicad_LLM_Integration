#!/usr/bin/env python3
"""
Fix white background on wxStaticText labels in AI dialogs.
Sets background style to transparent so the synthwave gradient shows through.
"""
import re
import os

def fix_transparent_labels(filepath):
    """Add SetBackgroundStyle(wxBG_STYLE_TRANSPARENT) after wxStaticText creation."""

    with open(filepath, 'r', encoding='utf-8') as f:
        content = f.read()

    original = content

    # Pattern to match wxStaticText creation followed by SetForegroundColour
    # We need to add SetBackgroundStyle BEFORE SetForegroundColour

    # Pattern 1: Named member variables like m_titleLabel = new wxStaticText(...)
    # Add SetBackgroundStyle after SetForegroundColour for these

    # Find all wxStaticText creations and add transparent background
    # Pattern: variable = new wxStaticText(...);
    # Followed by possible method calls

    lines = content.split('\n')
    new_lines = []
    i = 0

    while i < len(lines):
        line = lines[i]
        new_lines.append(line)

        # Check if this line creates a wxStaticText
        if 'new wxStaticText(' in line and 'SetBackgroundStyle' not in line:
            # Get the variable name
            match = re.search(r'(\w+)\s*=\s*new wxStaticText\(', line)
            if match:
                var_name = match.group(1)

                # Look at the next few lines to see if SetBackgroundStyle is already there
                has_transparent = False
                for j in range(i+1, min(i+5, len(lines))):
                    if 'SetBackgroundStyle' in lines[j] and var_name in lines[j]:
                        has_transparent = True
                        break
                    if 'mainSizer->Add' in lines[j] or 'new wx' in lines[j]:
                        break

                if not has_transparent:
                    # Find the indentation
                    indent_match = re.match(r'^(\s*)', line)
                    indent = indent_match.group(1) if indent_match else '    '

                    # Add the SetBackgroundStyle line after the current line
                    # Look for SetForegroundColour to insert before it, or just after creation
                    found_color = False
                    for j in range(i+1, min(i+10, len(lines))):
                        if var_name in lines[j] and 'SetForegroundColour' in lines[j]:
                            # Insert before this line
                            insert_line = f'{indent}{var_name}->SetBackgroundStyle( wxBG_STYLE_TRANSPARENT );'
                            # We need to insert at position j in new_lines
                            # But we're building new_lines as we go, so mark for later
                            found_color = True
                            break

        i += 1

    # Better approach: use regex substitution
    # For each wxStaticText variable, add SetBackgroundStyle after its creation

    # Reset and use a different approach
    content = original

    # Find all wxStaticText variable names
    pattern = r'(\s*)(\w+)\s*=\s*new wxStaticText\([^;]+;\n'

    def add_transparent(match):
        indent = match.group(1)
        var_name = match.group(2)
        original_line = match.group(0)

        # Check if already has SetBackgroundStyle
        return original_line + f'{indent}{var_name}->SetBackgroundStyle( wxBG_STYLE_TRANSPARENT );\n'

    content = re.sub(pattern, add_transparent, content)

    # Also handle multi-line wxStaticText creations
    # Pattern for cases where wxStaticText spans multiple lines
    pattern2 = r'(\s*)(\w+)\s*=\s*new wxStaticText\(\s*\w+,\s*\w+,\s*wxT\([^)]+\)\s*\);\n'
    content = re.sub(pattern2, add_transparent, content)

    if content != original:
        with open(filepath, 'w', encoding='utf-8') as f:
            f.write(content)
        return True
    return False


def fix_file_manually(filepath):
    """More targeted fix - add SetBackgroundStyle after specific patterns."""

    with open(filepath, 'r', encoding='utf-8') as f:
        content = f.read()

    original = content

    # List of patterns to fix - variable name followed by SetForegroundColour
    # We insert SetBackgroundStyle before SetForegroundColour

    patterns = [
        # m_titleLabel
        (r'(m_titleLabel->SetFont\([^;]+;\n)(\s*)(m_titleLabel->SetForegroundColour)',
         r'\1\2m_titleLabel->SetBackgroundStyle( wxBG_STYLE_TRANSPARENT );\n\2\3'),

        # m_descLabel or subtitle
        (r'(wxStaticText\* subtitle = new wxStaticText[^;]+;\n)(\s*)(subtitle->SetForegroundColour)',
         r'\1\2subtitle->SetBackgroundStyle( wxBG_STYLE_TRANSPARENT );\n\2\3'),

        # m_statusLabel
        (r'(m_statusLabel = new wxStaticText[^;]+;\n)(\s*)(m_statusLabel->SetForegroundColour)',
         r'\1\2m_statusLabel->SetBackgroundStyle( wxBG_STYLE_TRANSPARENT );\n\2\3'),

        # Generic pattern for any label
        (r'(\w+Label)\s*=\s*new wxStaticText\([^;]+;\n(\s*)\1->SetForegroundColour',
         r'\1 = new wxStaticText(...;\n\2\1->SetBackgroundStyle( wxBG_STYLE_TRANSPARENT );\n\2\1->SetForegroundColour'),
    ]

    # Better: just find all wxStaticText creations and ensure they have SetBackgroundStyle

    # Find lines with wxStaticText creation
    lines = content.split('\n')
    result_lines = []
    i = 0

    while i < len(lines):
        line = lines[i]
        result_lines.append(line)

        # Check if this line creates a wxStaticText (ends the statement)
        if 'new wxStaticText(' in line and line.rstrip().endswith(';'):
            # Extract variable name
            match = re.search(r'(\w+)\s*=\s*new wxStaticText', line)
            if match:
                var_name = match.group(1)
                indent_match = re.match(r'^(\s*)', line)
                indent = indent_match.group(1) if indent_match else '    '

                # Check if next line is SetBackgroundStyle
                if i + 1 < len(lines) and 'SetBackgroundStyle' not in lines[i + 1]:
                    # Insert SetBackgroundStyle
                    result_lines.append(f'{indent}{var_name}->SetBackgroundStyle( wxBG_STYLE_TRANSPARENT );')

        i += 1

    new_content = '\n'.join(result_lines)

    if new_content != original:
        with open(filepath, 'w', encoding='utf-8') as f:
            f.write(new_content)
        print(f'Fixed: {filepath}')
        return True
    else:
        print(f'No changes needed: {filepath}')
        return False


if __name__ == '__main__':
    base_path = 'kicad-source/eeschema/dialogs'

    files = [
        'dialog_ask_gemini.cpp',
        'dialog_bom_optimizer.cpp',
        'dialog_power_analysis.cpp',
        'dialog_design_review.cpp'
    ]

    for filename in files:
        filepath = os.path.join(base_path, filename)
        if os.path.exists(filepath):
            fix_file_manually(filepath)
        else:
            print(f'File not found: {filepath}')
