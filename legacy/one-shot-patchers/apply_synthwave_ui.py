#!/usr/bin/env python3
"""
Apply Synthwave UI theme to sch_edit_frame.cpp
"""
import os

path = os.path.join(os.path.dirname(__file__), 'kicad-source', 'eeschema', 'sch_edit_frame.cpp')

with open(path, 'r', encoding='utf-8') as f:
    content = f.read()

# Check if synthwave code is already present
if 'SYNTHWAVE UI THEME' in content:
    print('Synthwave UI theme already applied!')
    exit(0)

# The code to insert after FinishAUIInitialization()
synthwave_code = '''
    // =========================================================================
    // SYNTHWAVE UI THEME - Apply retro neon colors to all UI panels
    // =========================================================================
    {
        // Synthwave color palette
        wxColour synthBgDark( 13, 2, 33 );      // Deep purple/black
        wxColour synthBgPanel( 20, 5, 45 );     // Slightly lighter for panels
        wxColour synthCyan( 0, 255, 255 );      // Neon cyan for text
        wxColour synthPink( 255, 41, 117 );     // Hot pink accent
        wxColour synthPurple( 157, 78, 221 );   // Purple accent
        wxColour synthYellow( 255, 230, 109 );  // Yellow accent

        // Apply to main frame
        SetBackgroundColour( synthBgDark );

        // Helper lambda to apply synthwave theme to a panel and its children
        auto applySynthwaveToPanel = [&]( wxWindow* panel ) {
            if( !panel ) return;
            panel->SetBackgroundColour( synthBgPanel );
            panel->SetForegroundColour( synthCyan );

            // Apply to all children recursively
            wxWindowList& children = panel->GetChildren();
            for( wxWindow* child : children )
            {
                child->SetBackgroundColour( synthBgPanel );
                child->SetForegroundColour( synthCyan );

                // Special handling for property grid
                if( wxPropertyGrid* grid = dynamic_cast<wxPropertyGrid*>( child ) )
                {
                    grid->SetCaptionBackgroundColour( wxColour( 30, 10, 60 ) );
                    grid->SetCaptionTextColour( synthPink );
                    grid->SetCellBackgroundColour( synthBgPanel );
                    grid->SetCellTextColour( synthCyan );
                    grid->SetLineColour( synthPurple );
                    grid->SetMarginColour( wxColour( 25, 8, 50 ) );
                    grid->SetSelectionBackgroundColour( wxColour( 60, 20, 100 ) );
                    grid->SetSelectionTextColour( synthYellow );
                }

                // Special handling for tree controls
                if( wxTreeCtrl* tree = dynamic_cast<wxTreeCtrl*>( child ) )
                {
                    tree->SetBackgroundColour( synthBgPanel );
                    tree->SetForegroundColour( synthCyan );
                }

                // Recursively theme grandchildren
                wxWindowList& grandchildren = child->GetChildren();
                for( wxWindow* grandchild : grandchildren )
                {
                    grandchild->SetBackgroundColour( synthBgPanel );
                    grandchild->SetForegroundColour( synthCyan );
                }
            }
            panel->Refresh();
        };

        // Apply to all panels
        applySynthwaveToPanel( m_hierarchy );
        applySynthwaveToPanel( m_searchPane );
        applySynthwaveToPanel( m_propertiesPanel );
        applySynthwaveToPanel( m_selectionFilterPanel );
        applySynthwaveToPanel( m_designBlocksPane );

        // Apply to toolbars
        if( m_mainToolBar )
        {
            m_mainToolBar->SetBackgroundColour( synthBgDark );
            m_mainToolBar->Refresh();
        }
        if( m_optionsToolBar )
        {
            m_optionsToolBar->SetBackgroundColour( synthBgDark );
            m_optionsToolBar->Refresh();
        }
        if( m_drawToolBar )
        {
            m_drawToolBar->SetBackgroundColour( synthBgDark );
            m_drawToolBar->Refresh();
        }

        // Apply to message panel
        if( m_messagePanel )
        {
            m_messagePanel->SetBackgroundColour( synthBgDark );
            m_messagePanel->SetForegroundColour( synthCyan );
            m_messagePanel->Refresh();
        }

        // Force AUI manager to use dark colors for pane borders and captions
        wxAuiDockArt* art = m_auimgr.GetArtProvider();
        if( art )
        {
            art->SetColour( wxAUI_DOCKART_BACKGROUND_COLOUR, synthBgDark );
            art->SetColour( wxAUI_DOCKART_SASH_COLOUR, synthPurple );
            art->SetColour( wxAUI_DOCKART_ACTIVE_CAPTION_COLOUR, wxColour( 60, 20, 100 ) );
            art->SetColour( wxAUI_DOCKART_ACTIVE_CAPTION_GRADIENT_COLOUR, synthBgDark );
            art->SetColour( wxAUI_DOCKART_ACTIVE_CAPTION_TEXT_COLOUR, synthPink );
            art->SetColour( wxAUI_DOCKART_INACTIVE_CAPTION_COLOUR, wxColour( 30, 10, 60 ) );
            art->SetColour( wxAUI_DOCKART_INACTIVE_CAPTION_GRADIENT_COLOUR, synthBgDark );
            art->SetColour( wxAUI_DOCKART_INACTIVE_CAPTION_TEXT_COLOUR, synthCyan );
            art->SetColour( wxAUI_DOCKART_BORDER_COLOUR, synthPurple );
            art->SetColour( wxAUI_DOCKART_GRIPPER_COLOUR, synthPurple );
        }
    }
    // =========================================================================
'''

# Find the insertion point after FinishAUIInitialization()
marker = 'FinishAUIInitialization();'
idx = content.find(marker)
if idx == -1:
    print('ERROR: Could not find FinishAUIInitialization() marker')
    exit(1)

# Find the end of that line
end_of_line = content.find('\n', idx)
if end_of_line == -1:
    print('ERROR: Could not find end of line')
    exit(1)

# Insert the synthwave code after FinishAUIInitialization()
new_content = content[:end_of_line+1] + synthwave_code + content[end_of_line+1:]

with open(path, 'w', encoding='utf-8') as f:
    f.write(new_content)

print('Synthwave UI theme applied successfully!')
