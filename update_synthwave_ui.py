#!/usr/bin/env python3
"""
Update the synthwave UI code to properly access the property grid
"""
import os

path = os.path.join(os.path.dirname(__file__), 'kicad-source', 'eeschema', 'sch_edit_frame.cpp')

with open(path, 'r', encoding='utf-8') as f:
    content = f.read()

# Find and replace the synthwave section with improved code
old_synthwave = '''    // =========================================================================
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
    // ========================================================================='''

new_synthwave = '''    // =========================================================================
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

        // Helper lambda to recursively apply theme to all windows
        std::function<void(wxWindow*)> applyThemeRecursive = [&]( wxWindow* window ) {
            if( !window ) return;

            window->SetBackgroundColour( synthBgPanel );
            window->SetForegroundColour( synthCyan );

            // Apply to all children
            for( wxWindow* child : window->GetChildren() )
            {
                applyThemeRecursive( child );
            }
        };

        // Apply to all UI panels
        applyThemeRecursive( m_hierarchy );
        applyThemeRecursive( m_searchPane );
        applyThemeRecursive( m_propertiesPanel );
        applyThemeRecursive( m_selectionFilterPanel );
        applyThemeRecursive( m_designBlocksPane );

        // Directly apply to the property grid using the getter
        if( m_propertiesPanel )
        {
            wxPropertyGrid* grid = m_propertiesPanel->GetPropertyGrid();
            if( grid )
            {
                grid->SetBackgroundColour( synthBgPanel );
                grid->SetForegroundColour( synthCyan );
                grid->SetCaptionBackgroundColour( wxColour( 30, 10, 60 ) );
                grid->SetCaptionTextColour( synthPink );
                grid->SetCellBackgroundColour( synthBgPanel );
                grid->SetCellTextColour( synthCyan );
                grid->SetLineColour( synthPurple );
                grid->SetMarginColour( wxColour( 25, 8, 50 ) );
                grid->SetSelectionBackgroundColour( wxColour( 60, 20, 100 ) );
                grid->SetSelectionTextColour( synthYellow );
                grid->SetEmptySpaceColour( synthBgPanel );
                grid->Refresh();
            }
        }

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
    // ========================================================================='''

if old_synthwave in content:
    content = content.replace(old_synthwave, new_synthwave)
    with open(path, 'w', encoding='utf-8') as f:
        f.write(content)
    print('Updated synthwave UI code!')
else:
    print('Could not find old synthwave code to replace')
    # Write the old code for debugging
    print('Searching for SYNTHWAVE...')
    if 'SYNTHWAVE UI THEME' in content:
        idx = content.find('SYNTHWAVE UI THEME')
        print(f'Found at index {idx}')
        print('Content around it:')
        print(content[idx-50:idx+200])
