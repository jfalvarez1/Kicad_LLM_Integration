import os

cmake_path = r'C:\Users\juanf\Desktop\Claude\Kicad_Chatgpt\kicad-source\eeschema\CMakeLists.txt'

with open(cmake_path, 'r') as f:
    content = f.read()

# Add dialog_doc_generator.cpp after dialog_ask_gemini.cpp
old = '    dialogs/dialog_ask_gemini.cpp\n    dialogs/dialog_bom.cpp'
new = '    dialogs/dialog_ask_gemini.cpp\n    dialogs/dialog_doc_generator.cpp\n    dialogs/dialog_bom.cpp'

if 'dialog_doc_generator.cpp' not in content:
    content = content.replace(old, new)
    with open(cmake_path, 'w') as f:
        f.write(content)
    print('Added dialog_doc_generator.cpp to CMakeLists.txt')
else:
    print('dialog_doc_generator.cpp already in CMakeLists.txt')

print('Done!')
