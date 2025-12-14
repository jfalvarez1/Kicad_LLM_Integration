import re
import os

# Files to fix
files = [
    'kicad-source/eeschema/dialogs/dialog_bom_optimizer.cpp',
    'kicad-source/eeschema/dialogs/dialog_design_review.cpp',
    'kicad-source/eeschema/dialogs/dialog_doc_generator.cpp',
    'kicad-source/eeschema/dialogs/dialog_power_analysis.cpp',
]

for filepath in files:
    if not os.path.exists(filepath):
        print(f'File not found: {filepath}')
        continue
        
    with open(filepath, 'r') as f:
        content = f.read()
    
    modified = False
    
    # Check if file has OnPaint with potential issues
    # Pattern 1: Missing size check at start of OnPaint
    if 'int height = size.GetHeight();' in content and 'width < 10 || height < 10' not in content:
        # Add safety check after getting height
        content = content.replace(
            'int height = size.GetHeight();\n    int centerX = width / 2;',
            '''int height = size.GetHeight();

    // Safety check: avoid painting on zero-sized or very small window
    if( width < 10 || height < 10 )
    {
        dc.SetBackground( wxBrush( wxColour( 13, 2, 33 ) ) );
        dc.Clear();
        return;
    }

    int centerX = width / 2;'''
        )
        modified = True
        print(f'Added size safety check to {filepath}')
    
    # Pattern 2: horizonY without std::max
    if 'int horizonY = static_cast<int>( height * 0.55f );' in content:
        content = content.replace(
            'int horizonY = static_cast<int>( height * 0.55f );',
            'int horizonY = std::max( 1, static_cast<int>( height * 0.55f ) );'
        )
        modified = True
        print(f'Fixed horizonY in {filepath}')
    
    # Pattern 3: sunRadius without std::max
    if 'int sunRadius = static_cast<int>( std::min( width, height ) * 0.25f );' in content:
        content = content.replace(
            'int sunRadius = static_cast<int>( std::min( width, height ) * 0.25f );',
            'int sunRadius = std::max( 1, static_cast<int>( std::min( width, height ) * 0.25f ) );'
        )
        modified = True
        print(f'Fixed sunRadius in {filepath}')
    
    # Pattern 4: ground gradient division without groundHeight
    pattern4a = '    for( int y = horizonY; y < height; y++ )\n    {\n        float ratio = static_cast<float>( y - horizonY ) / static_cast<float>( height - horizonY );'
    if pattern4a in content:
        content = content.replace(
            pattern4a,
            '''    int groundHeight = std::max( 1, height - horizonY );  // Prevent division by zero
    for( int y = horizonY; y < height; y++ )
    {
        float ratio = static_cast<float>( y - horizonY ) / static_cast<float>( groundHeight );'''
        )
        modified = True
        print(f'Fixed ground gradient division in {filepath}')
    
    if modified:
        with open(filepath, 'w') as f:
            f.write(content)
        print(f'Saved {filepath}')
    else:
        print(f'No changes needed for {filepath}')

print('Done!')
