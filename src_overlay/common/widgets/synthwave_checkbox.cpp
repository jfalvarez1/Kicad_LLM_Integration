/*
 * This program source code file is part of KiCad, a free EDA CAD application.
 *
 * Copyright The KiCad Developers, see AUTHORS.txt for contributors.
 *
 * This program is free software: you can redistribute it and/or modify it
 * under the terms of the GNU General Public License as published by the
 * Free Software Foundation, either version 3 of the License, or (at your
 * option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include <widgets/synthwave_checkbox.h>
#include <wx/dcbuffer.h>
#include <wx/graphics.h>
#include <cmath>

// Synthwave color palette
const wxColour SYNTHWAVE_CHECKBOX::s_bgColor( 20, 5, 45 );        // Deep purple panel
const wxColour SYNTHWAVE_CHECKBOX::s_borderColor( 157, 78, 221 ); // Purple border
const wxColour SYNTHWAVE_CHECKBOX::s_checkColor( 0, 255, 255 );   // Cyan checkmark
const wxColour SYNTHWAVE_CHECKBOX::s_hoverColor( 60, 20, 100 );   // Hover highlight
const wxColour SYNTHWAVE_CHECKBOX::s_textColor( 0, 255, 255 );    // Cyan text
const wxColour SYNTHWAVE_CHECKBOX::s_glowColor( 255, 41, 117 );   // Pink glow

wxBEGIN_EVENT_TABLE( SYNTHWAVE_CHECKBOX, wxPanel )
    EVT_PAINT( SYNTHWAVE_CHECKBOX::OnPaint )
    EVT_LEFT_DOWN( SYNTHWAVE_CHECKBOX::OnMouse )
    EVT_ENTER_WINDOW( SYNTHWAVE_CHECKBOX::OnMouse )
    EVT_LEAVE_WINDOW( SYNTHWAVE_CHECKBOX::OnMouse )
    EVT_TIMER( wxID_ANY, SYNTHWAVE_CHECKBOX::OnTimer )
    EVT_SIZE( SYNTHWAVE_CHECKBOX::OnSize )
wxEND_EVENT_TABLE()


SYNTHWAVE_CHECKBOX::SYNTHWAVE_CHECKBOX( wxWindow* aParent, wxWindowID aId,
                                        const wxString& aLabel, const wxPoint& aPos,
                                        const wxSize& aSize ) :
        wxPanel( aParent, aId, aPos, aSize, wxFULL_REPAINT_ON_RESIZE | wxBORDER_NONE ),
        m_checked( false ),
        m_hover( false ),
        m_label( aLabel ),
        m_glowPhase( 0.0f ),
        m_animationEnabled( true ),
        m_animTimer( nullptr )
{
    SetBackgroundStyle( wxBG_STYLE_PAINT );
    SetBackgroundColour( s_bgColor );

    // Calculate minimum size based on label
    wxClientDC dc( this );
    wxSize textSize = dc.GetTextExtent( m_label );
    int minWidth = 20 + 8 + textSize.GetWidth() + 4;  // checkbox + gap + text + padding
    int minHeight = std::max( 20, textSize.GetHeight() + 4 );
    SetMinSize( wxSize( minWidth, minHeight ) );

    if( aSize == wxDefaultSize )
        SetSize( minWidth, minHeight );

    // Start animation timer
    m_animTimer = new wxTimer( this );
    m_animTimer->Start( 50 );
}


SYNTHWAVE_CHECKBOX::~SYNTHWAVE_CHECKBOX()
{
    if( m_animTimer )
    {
        m_animTimer->Stop();
        delete m_animTimer;
    }
}


void SYNTHWAVE_CHECKBOX::SetValue( bool aValue )
{
    if( m_checked != aValue )
    {
        m_checked = aValue;
        Refresh();
    }
}


void SYNTHWAVE_CHECKBOX::SetLabel( const wxString& aLabel )
{
    m_label = aLabel;

    // Recalculate size
    wxClientDC dc( this );
    wxSize textSize = dc.GetTextExtent( m_label );
    int minWidth = 20 + 8 + textSize.GetWidth() + 4;
    int minHeight = std::max( 20, textSize.GetHeight() + 4 );
    SetMinSize( wxSize( minWidth, minHeight ) );

    Refresh();
}


void SYNTHWAVE_CHECKBOX::SetToolTip( const wxString& aTip )
{
    wxPanel::SetToolTip( aTip );
}


void SYNTHWAVE_CHECKBOX::OnPaint( wxPaintEvent& aEvent )
{
    wxAutoBufferedPaintDC dc( this );
    wxSize size = GetClientSize();

    // Fill background
    dc.SetBrush( wxBrush( s_bgColor ) );
    dc.SetPen( *wxTRANSPARENT_PEN );
    dc.DrawRectangle( 0, 0, size.x, size.y );

    // Calculate checkbox position (vertically centered)
    int boxSize = 16;
    int boxX = 2;
    int boxY = ( size.y - boxSize ) / 2;

    // Draw checkbox background
    wxColour boxBg = m_hover ? s_hoverColor : s_bgColor;
    dc.SetBrush( wxBrush( boxBg ) );

    // Draw glow effect when checked
    if( m_checked && m_animationEnabled )
    {
        float glowIntensity = 0.3f + 0.2f * sin( m_glowPhase );
        wxColour glow( (int)( s_glowColor.Red() * glowIntensity ),
                       (int)( s_glowColor.Green() * glowIntensity ),
                       (int)( s_glowColor.Blue() * glowIntensity ) );

        dc.SetPen( wxPen( glow, 3 ) );
        dc.DrawRoundedRectangle( boxX - 1, boxY - 1, boxSize + 2, boxSize + 2, 3 );
    }

    // Draw checkbox border
    int borderWidth = m_hover ? 2 : 1;
    wxColour borderCol = m_checked ? s_checkColor : s_borderColor;
    dc.SetPen( wxPen( borderCol, borderWidth ) );
    dc.DrawRoundedRectangle( boxX, boxY, boxSize, boxSize, 2 );

    // Draw checkmark if checked
    if( m_checked )
    {
        dc.SetPen( wxPen( s_checkColor, 2 ) );

        // Draw checkmark lines
        int cy = boxY + boxSize / 2;

        // Checkmark path: small tick at bottom left to center, then up to right
        wxPoint points[3];
        points[0] = wxPoint( boxX + 3, cy );
        points[1] = wxPoint( boxX + boxSize / 2 - 1, boxY + boxSize - 4 );
        points[2] = wxPoint( boxX + boxSize - 3, boxY + 4 );

        dc.DrawLine( points[0], points[1] );
        dc.DrawLine( points[1], points[2] );
    }

    // Draw label text
    dc.SetFont( GetFont() );
    dc.SetTextForeground( m_hover ? s_glowColor : s_textColor );

    int textX = boxX + boxSize + 6;
    int textY = ( size.y - dc.GetTextExtent( m_label ).GetHeight() ) / 2;
    dc.DrawText( m_label, textX, textY );
}


void SYNTHWAVE_CHECKBOX::OnMouse( wxMouseEvent& aEvent )
{
    if( aEvent.GetEventType() == wxEVT_LEFT_DOWN )
    {
        m_checked = !m_checked;
        Refresh();

        // Send event to parent
        wxCommandEvent event( wxEVT_CHECKBOX, GetId() );
        event.SetInt( m_checked ? 1 : 0 );
        event.SetEventObject( this );
        ProcessWindowEvent( event );
    }
    else if( aEvent.GetEventType() == wxEVT_ENTER_WINDOW )
    {
        m_hover = true;
        Refresh();
    }
    else if( aEvent.GetEventType() == wxEVT_LEAVE_WINDOW )
    {
        m_hover = false;
        Refresh();
    }

    aEvent.Skip();
}


void SYNTHWAVE_CHECKBOX::OnTimer( wxTimerEvent& aEvent )
{
    if( m_animationEnabled && m_checked )
    {
        m_glowPhase += 0.15f;
        if( m_glowPhase > 6.28318f )
            m_glowPhase -= 6.28318f;

        Refresh();
    }
}


void SYNTHWAVE_CHECKBOX::OnSize( wxSizeEvent& aEvent )
{
    Refresh();
    aEvent.Skip();
}
