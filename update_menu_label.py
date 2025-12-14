import os

path = r'C:\Users\juanf\Desktop\Claude\Kicad_Chatgpt\kicad-source\eeschema\tools\sch_actions.cpp'

with open(path, 'r') as f:
    content = f.read()

# Update the menu label and tooltip
old = '''TOOL_ACTION SCH_ACTIONS::askGemini( TOOL_ACTION_ARGS()
        .Name( "eeschema.EditorControl.askGemini" )
        .Scope( AS_GLOBAL )
        .FriendlyName( _( "Ask Gemini AI..." ) )
        .Tooltip( _( "Query Google Gemini AI about the schematic or selected components" ) )
        .Icon( BITMAPS::info ) );'''

new = '''TOOL_ACTION SCH_ACTIONS::askGemini( TOOL_ACTION_ARGS()
        .Name( "eeschema.EditorControl.askGemini" )
        .Scope( AS_GLOBAL )
        .FriendlyName( _( "AI Assistant..." ) )
        .Tooltip( _( "Query AI about the schematic (Gemini, OpenAI, Claude, Ollama)" ) )
        .Icon( BITMAPS::info ) );'''

content = content.replace(old, new)

with open(path, 'w') as f:
    f.write(content)

print('Menu label updated to AI Assistant')
