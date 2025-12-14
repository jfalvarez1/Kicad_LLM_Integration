#!/usr/bin/env python3
content = '''

// ============================================================================
// SYNTHWAVE_PANEL Implementation
// ============================================================================

SYNTHWAVE_PANEL::SYNTHWAVE_PANEL( wxWindow* aParent ) :
        wxPanel( aParent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxFULL_REPAINT_ON_RESIZE ),
        m_animPhase( 0.0f )
{
    SetBackgroundStyle( wxBG_STYLE_PAINT );
    Bind( wxEVT_PAINT, &SYNTHWAVE_PANEL::OnPaint, this );
    Bind( wxEVT_ERASE_BACKGROUND, &SYNTHWAVE_PANEL::OnEraseBackground, this );
}


void SYNTHWAVE_PANEL::OnPaint( wxPaintEvent& aEvent )
{
    wxBufferedPaintDC dc( this );
    wxSize size = GetClientSize();

    wxColour topColor( 13, 2, 33 );
    wxColour bottomColor( 40, 15, 80 );

    for( int y = 0; y < size.GetHeight(); y++ )
    {
        float ratio = static_cast<float>( y ) / static_cast<float>( size.GetHeight() );
        int r = topColor.Red() + static_cast<int>( ( bottomColor.Red() - topColor.Red() ) * ratio );
        int g = topColor.Green() + static_cast<int>( ( bottomColor.Green() - topColor.Green() ) * ratio );
        int b = topColor.Blue() + static_cast<int>( ( bottomColor.Blue() - topColor.Blue() ) * ratio );
        dc.SetPen( wxPen( wxColour( r, g, b ) ) );
        dc.DrawLine( 0, y, size.GetWidth(), y );
    }

    dc.SetPen( wxPen( wxColour( 255, 41, 117, 60 ), 1 ) );
    int horizonY = size.GetHeight() / 2;
    float gridOffset = fmod( m_animPhase * 50.0f, 30.0f );

    for( int i = 0; i < 20; i++ )
    {
        float perspectiveFactor = static_cast<float>( i + 1 ) / 20.0f;
        int y = horizonY + static_cast<int>( ( size.GetHeight() - horizonY ) * perspectiveFactor );
        y += static_cast<int>( gridOffset * perspectiveFactor );
        if( y < size.GetHeight() )
        {
            int alpha = static_cast<int>( 40 + 60 * perspectiveFactor );
            dc.SetPen( wxPen( wxColour( 255, 41, 117, alpha ), 1 ) );
            dc.DrawLine( 0, y, size.GetWidth(), y );
        }
    }

    int centerX = size.GetWidth() / 2;
    for( int i = -10; i <= 10; i++ )
    {
        int bottomX = centerX + i * 80;
        int topX = centerX + i * 10;
        dc.SetPen( wxPen( wxColour( 0, 255, 255, 40 ), 1 ) );
        dc.DrawLine( topX, horizonY, bottomX, size.GetHeight() );
    }

    int sunY = horizonY - 30;
    int sunRadius = 40;
    for( int r = sunRadius; r > 0; r -= 2 )
    {
        int alpha = static_cast<int>( 100 * static_cast<float>( r ) / sunRadius );
        float pulse = 0.8f + 0.2f * sin( m_animPhase * 3.0f );
        dc.SetBrush( wxBrush( wxColour( 255, static_cast<int>( 100 * pulse ), 0, alpha ) ) );
        dc.SetPen( *wxTRANSPARENT_PEN );
        dc.DrawCircle( centerX, sunY, r );
    }

    dc.SetPen( wxPen( wxColour( 13, 2, 33 ), 3 ) );
    for( int i = 0; i < 5; i++ )
    {
        int lineY = sunY - sunRadius + 20 + i * 12;
        if( lineY > sunY - sunRadius && lineY < sunY + sunRadius )
            dc.DrawLine( centerX - sunRadius, lineY, centerX + sunRadius, lineY );
    }
}
'''
import os
path = os.path.join(os.path.dirname(__file__), 'kicad-source', 'eeschema', 'dialogs', 'dialog_ask_gemini.cpp')
with open(path, 'a') as f:
    f.write(content)
print('Part 2 done')
