#!/usr/bin/env python3
content = '''

// ============================================================================
// NEON_BUTTON Implementation
// ============================================================================

NEON_BUTTON::NEON_BUTTON( wxWindow* aParent, wxWindowID aId, const wxString& aLabel,
                          const wxColour& aGlowColor ) :
        wxPanel( aParent, aId, wxDefaultPosition, wxSize( 150, 40 ), wxFULL_REPAINT_ON_RESIZE ),
        m_label( aLabel ),
        m_glowColor( aGlowColor ),
        m_glowIntensity( 0.5f ),
        m_hovered( false ),
        m_pressed( false ),
        m_enabled( true )
{
    SetBackgroundStyle( wxBG_STYLE_PAINT );
    SetCursor( wxCursor( wxCURSOR_HAND ) );
    Bind( wxEVT_PAINT, &NEON_BUTTON::OnPaint, this );
    Bind( wxEVT_ERASE_BACKGROUND, &NEON_BUTTON::OnEraseBackground, this );
    Bind( wxEVT_ENTER_WINDOW, &NEON_BUTTON::OnMouseEnter, this );
    Bind( wxEVT_LEAVE_WINDOW, &NEON_BUTTON::OnMouseLeave, this );
    Bind( wxEVT_LEFT_DOWN, &NEON_BUTTON::OnMouseDown, this );
    Bind( wxEVT_LEFT_UP, &NEON_BUTTON::OnMouseUp, this );
}

void NEON_BUTTON::SetGlowIntensity( float aIntensity ) { m_glowIntensity = aIntensity; Refresh(); }

void NEON_BUTTON::OnPaint( wxPaintEvent& aEvent )
{
    wxBufferedPaintDC dc( this );
    wxSize size = GetClientSize();

    dc.SetBrush( wxBrush( wxColour( 20, 5, 40 ) ) );
    dc.SetPen( *wxTRANSPARENT_PEN );
    dc.DrawRectangle( 0, 0, size.GetWidth(), size.GetHeight() );

    float intensity = m_enabled ? m_glowIntensity : 0.2f;
    if( m_hovered && m_enabled ) intensity = std::min( 1.0f, intensity + 0.3f );
    if( m_pressed && m_enabled ) intensity = 1.0f;

    for( int i = 4; i >= 0; i-- )
    {
        int alpha = static_cast<int>( 30 * intensity * ( 5 - i ) / 5.0f );
        dc.SetPen( wxPen( wxColour( m_glowColor.Red(), m_glowColor.Green(), m_glowColor.Blue(), alpha ), 2 ) );
        dc.SetBrush( *wxTRANSPARENT_BRUSH );
        dc.DrawRoundedRectangle( i, i, size.GetWidth() - 2 * i, size.GetHeight() - 2 * i, 5 );
    }

    int borderAlpha = static_cast<int>( 150 + 105 * intensity );
    dc.SetPen( wxPen( wxColour( m_glowColor.Red(), m_glowColor.Green(), m_glowColor.Blue(), borderAlpha ), 2 ) );
    dc.SetBrush( *wxTRANSPARENT_BRUSH );
    dc.DrawRoundedRectangle( 2, 2, size.GetWidth() - 4, size.GetHeight() - 4, 5 );

    wxFont font = GetFont();
    font.SetWeight( wxFONTWEIGHT_BOLD );
    dc.SetFont( font );
    wxSize textSize = dc.GetTextExtent( m_label );
    int textX = ( size.GetWidth() - textSize.GetWidth() ) / 2;
    int textY = ( size.GetHeight() - textSize.GetHeight() ) / 2;

    if( m_enabled )
    {
        dc.SetTextForeground( wxColour( m_glowColor.Red(), m_glowColor.Green(), m_glowColor.Blue(), static_cast<int>( 80 * intensity ) ) );
        dc.DrawText( m_label, textX - 1, textY );
        dc.DrawText( m_label, textX + 1, textY );
        dc.DrawText( m_label, textX, textY - 1 );
        dc.DrawText( m_label, textX, textY + 1 );
    }
    dc.SetTextForeground( m_enabled ? wxColour( 255, 255, 255 ) : wxColour( 100, 100, 100 ) );
    dc.DrawText( m_label, textX, textY );
}

void NEON_BUTTON::OnMouseEnter( wxMouseEvent& aEvent ) { m_hovered = true; Refresh(); aEvent.Skip(); }
void NEON_BUTTON::OnMouseLeave( wxMouseEvent& aEvent ) { m_hovered = false; m_pressed = false; Refresh(); aEvent.Skip(); }
void NEON_BUTTON::OnMouseDown( wxMouseEvent& aEvent ) { if( m_enabled ) { m_pressed = true; Refresh(); } aEvent.Skip(); }
void NEON_BUTTON::OnMouseUp( wxMouseEvent& aEvent )
{
    if( m_enabled && m_pressed )
    {
        m_pressed = false;
        Refresh();
        wxCommandEvent clickEvent( wxEVT_BUTTON, GetId() );
        clickEvent.SetEventObject( this );
        ProcessWindowEvent( clickEvent );
    }
    aEvent.Skip();
}
'''
import os
path = os.path.join(os.path.dirname(__file__), 'kicad-source', 'eeschema', 'dialogs', 'dialog_ask_gemini.cpp')
with open(path, 'a') as f:
    f.write(content)
print('Part 3 done')
