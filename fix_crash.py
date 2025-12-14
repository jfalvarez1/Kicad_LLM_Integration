import re

path = 'kicad-source/eeschema/dialogs/dialog_ask_gemini.cpp'
with open(path, 'r') as f:
    content = f.read()

# Pattern to find: OnPaint function and replace with safety check
old_pattern = r'''void SYNTHWAVE_PANEL::OnPaint\( wxPaintEvent& aEvent \)
\{
    wxBufferedPaintDC dc\( this \);
    wxSize size = GetClientSize\(\);
    int width = size\.GetWidth\(\);
    int height = size\.GetHeight\(\);
    int centerX = width / 2;

    // Horizon line at 55% from top \(gives more sky for the sunset\)
    int horizonY = static_cast<int>\( height \* 0\.55f \);'''

new_code = '''void SYNTHWAVE_PANEL::OnPaint( wxPaintEvent& aEvent )
{
    wxBufferedPaintDC dc( this );
    wxSize size = GetClientSize();
    int width = size.GetWidth();
    int height = size.GetHeight();

    // Safety check: avoid painting on zero-sized or very small window
    if( width < 10 || height < 10 )
    {
        dc.SetBackground( wxBrush( wxColour( 13, 2, 33 ) ) );
        dc.Clear();
        return;
    }

    int centerX = width / 2;

    // Horizon line at 55% from top (gives more sky for the sunset)
    int horizonY = std::max( 1, static_cast<int>( height * 0.55f ) );'''

# Try to replace
new_content = re.sub(old_pattern, new_code, content)

if new_content != content:
    with open(path, 'w') as f:
        f.write(new_content)
    print('Successfully added safety checks to SYNTHWAVE_PANEL::OnPaint')
else:
    print('Pattern not found - may already be fixed or pattern mismatch')
    # Print current OnPaint start for debug
    match = re.search(r'void SYNTHWAVE_PANEL::OnPaint[^}]{200}', content)
    if match:
        print('Current function start:')
        print(match.group(0)[:300])
