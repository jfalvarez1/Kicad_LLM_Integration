import os

# Add tool actions to sch_actions.h
actions_h_path = r'C:\Users\juanf\Desktop\Claude\Kicad_Chatgpt\kicad-source\eeschema\tools\sch_actions.h'

with open(actions_h_path, 'r') as f:
    content = f.read()

old = '''    // LLM AI Assistant
    static TOOL_ACTION askGemini;'''

new = '''    // LLM AI Assistant
    static TOOL_ACTION askGemini;
    static TOOL_ACTION generateDocumentation;
    static TOOL_ACTION bomOptimizer;
    static TOOL_ACTION powerAnalysis;
    static TOOL_ACTION designReview;'''

if 'generateDocumentation' not in content:
    content = content.replace(old, new)
    with open(actions_h_path, 'w') as f:
        f.write(content)
    print('Updated sch_actions.h')
else:
    print('sch_actions.h already has AI actions')

# Add tool action definitions to sch_actions.cpp
actions_cpp_path = r'C:\Users\juanf\Desktop\Claude\Kicad_Chatgpt\kicad-source\eeschema\tools\sch_actions.cpp'

with open(actions_cpp_path, 'r') as f:
    content = f.read()

# Find the askGemini action and add new ones after it
old_action = '''TOOL_ACTION SCH_ACTIONS::askGemini( TOOL_ACTION_ARGS()
        .Name( "eeschema.EditorControl.askGemini" )
        .Scope( AS_GLOBAL )
        .FriendlyName( _( "AI Assistant..." ) )
        .Tooltip( _( "Query AI about the schematic (Gemini, OpenAI, Claude, Ollama)" ) )
        .Icon( BITMAPS::info ) );'''

new_actions = '''TOOL_ACTION SCH_ACTIONS::askGemini( TOOL_ACTION_ARGS()
        .Name( "eeschema.EditorControl.askGemini" )
        .Scope( AS_GLOBAL )
        .FriendlyName( _( "AI Assistant..." ) )
        .Tooltip( _( "Query AI about the schematic (Gemini, OpenAI, Claude, Ollama)" ) )
        .Icon( BITMAPS::info ) );

TOOL_ACTION SCH_ACTIONS::generateDocumentation( TOOL_ACTION_ARGS()
        .Name( "eeschema.EditorControl.generateDocumentation" )
        .Scope( AS_GLOBAL )
        .FriendlyName( _( "AI Documentation Generator..." ) )
        .Tooltip( _( "Generate technical documentation from schematic using AI" ) )
        .Icon( BITMAPS::annotate ) );

TOOL_ACTION SCH_ACTIONS::bomOptimizer( TOOL_ACTION_ARGS()
        .Name( "eeschema.EditorControl.bomOptimizer" )
        .Scope( AS_GLOBAL )
        .FriendlyName( _( "AI BOM Optimizer..." ) )
        .Tooltip( _( "Analyze and optimize Bill of Materials using AI" ) )
        .Icon( BITMAPS::spreadsheet ) );

TOOL_ACTION SCH_ACTIONS::powerAnalysis( TOOL_ACTION_ARGS()
        .Name( "eeschema.EditorControl.powerAnalysis" )
        .Scope( AS_GLOBAL )
        .FriendlyName( _( "AI Power Analysis..." ) )
        .Tooltip( _( "Analyze power distribution and consumption using AI" ) )
        .Icon( BITMAPS::sim_probe ) );

TOOL_ACTION SCH_ACTIONS::designReview( TOOL_ACTION_ARGS()
        .Name( "eeschema.EditorControl.designReview" )
        .Scope( AS_GLOBAL )
        .FriendlyName( _( "AI Design Review..." ) )
        .Tooltip( _( "Generate design review checklist using AI" ) )
        .Icon( BITMAPS::erc ) );'''

if 'generateDocumentation' not in content:
    content = content.replace(old_action, new_actions)
    with open(actions_cpp_path, 'w') as f:
        f.write(content)
    print('Updated sch_actions.cpp')
else:
    print('sch_actions.cpp already has AI actions')

# Add to menubar.cpp - in Tools menu after askGemini
menubar_path = r'C:\Users\juanf\Desktop\Claude\Kicad_Chatgpt\kicad-source\eeschema\menubar.cpp'

with open(menubar_path, 'r') as f:
    content = f.read()

old_menu = '''    toolsMenu->AppendSeparator();
    toolsMenu->Add( SCH_ACTIONS::askGemini );

    //-- Preferences menu'''

new_menu = '''    toolsMenu->AppendSeparator();
    toolsMenu->Add( SCH_ACTIONS::askGemini );
    toolsMenu->Add( SCH_ACTIONS::generateDocumentation );
    toolsMenu->Add( SCH_ACTIONS::bomOptimizer );
    toolsMenu->Add( SCH_ACTIONS::powerAnalysis );
    toolsMenu->Add( SCH_ACTIONS::designReview );

    //-- Preferences menu'''

if 'generateDocumentation' not in content:
    content = content.replace(old_menu, new_menu)
    with open(menubar_path, 'w') as f:
        f.write(content)
    print('Updated menubar.cpp')
else:
    print('menubar.cpp already has AI menu items')

print('Done adding AI feature actions!')
