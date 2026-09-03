/*
 * AI UI Components - Shared Synthwave-themed UI elements for KiCad AI dialogs
 * Modern UI best practices implementation
 *
 * Copyright The KiCad Developers, see AUTHORS.txt for contributors.
 * GNU GPL v2 or later
 */

#ifndef AI_UI_COMPONENTS_H
#define AI_UI_COMPONENTS_H

#include <wx/panel.h>
#include <wx/dcbuffer.h>
#include <wx/timer.h>
#include <wx/stattext.h>
#include <wx/sizer.h>
#include <wx/gauge.h>
#include <wx/listctrl.h>
#include <wx/choice.h>
#include <wx/textctrl.h>
#include <cmath>

// ============================================================================
// SYNTHWAVE COLOR PALETTE - Consistent across all AI dialogs
// ============================================================================
namespace AI_COLORS
{
    // Primary colors
    static const wxColour BG_DARK( 13, 2, 33 );        // Deep purple-black
    static const wxColour BG_MID( 25, 10, 56 );        // Mid purple
    static const wxColour BG_LIGHT( 40, 20, 80 );      // Light purple

    // Accent colors
    static const wxColour NEON_PINK( 255, 41, 117 );   // Hot pink
    static const wxColour NEON_CYAN( 0, 255, 255 );    // Electric cyan
    static const wxColour NEON_PURPLE( 157, 78, 221 ); // Bright purple
    static const wxColour NEON_YELLOW( 255, 230, 109 );// Warm yellow
    static const wxColour NEON_GREEN( 0, 255, 150 );   // Matrix green
    static const wxColour NEON_ORANGE( 255, 140, 0 );  // Sunset orange

    // Status colors
    static const wxColour STATUS_OK( 0, 255, 150 );
    static const wxColour STATUS_WARN( 255, 200, 0 );
    static const wxColour STATUS_ERROR( 255, 60, 60 );
    static const wxColour STATUS_INFO( 100, 200, 255 );

    // Text colors
    static const wxColour TEXT_PRIMARY( 255, 255, 255 );
    static const wxColour TEXT_SECONDARY( 180, 180, 200 );
    static const wxColour TEXT_MUTED( 120, 120, 140 );

    // Grid/decoration colors
    static const wxColour GRID_LINE( 60, 30, 90 );
    static const wxColour GLOW_PINK( 255, 41, 117 );
    static const wxColour GLOW_CYAN( 0, 200, 255 );
}

// ============================================================================
// SPACING CONSTANTS - 8px grid system
// ============================================================================
namespace AI_SPACING
{
    static const int XS = 4;    // Extra small
    static const int SM = 8;    // Small
    static const int MD = 16;   // Medium
    static const int LG = 24;   // Large
    static const int XL = 32;   // Extra large
    static const int XXL = 48;  // Double extra large
}

// ============================================================================
// AI_GLOW_PANEL - Background panel with animated gradient and grid
// ============================================================================
class AI_GLOW_PANEL : public wxPanel
{
public:
    AI_GLOW_PANEL( wxWindow* parent, bool showGrid = true, bool showSun = false )
        : wxPanel( parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxFULL_REPAINT_ON_RESIZE ),
          m_animPhase( 0.0f ), m_showGrid( showGrid ), m_showSun( showSun ),
          m_glowColor( AI_COLORS::NEON_PINK )
    {
        SetBackgroundStyle( wxBG_STYLE_PAINT );
        Bind( wxEVT_PAINT, &AI_GLOW_PANEL::OnPaint, this );
        Bind( wxEVT_ERASE_BACKGROUND, []( wxEraseEvent& ) {} );
    }

    void SetAnimationPhase( float phase ) { m_animPhase = phase; Refresh(); }
    void SetGlowColor( const wxColour& color ) { m_glowColor = color; }
    void SetShowGrid( bool show ) { m_showGrid = show; }
    void SetShowSun( bool show ) { m_showSun = show; }

    /**
     * Height of the decorative band at the top of the panel.
     *
     * Dialogs reserve exactly this much before laying anything out, so no control is ever
     * positioned over the scene. Painting scenery behind opaque widgets half-hides the art
     * and drops labels onto grid lines; giving it its own strip makes it deliberate.
     */
    static int SceneBandHeight() { return 118; }

private:
    void OnPaint( wxPaintEvent& )
    {
        wxBufferedPaintDC dc( this );
        const wxSize size = GetClientSize();
        const int width = size.GetWidth();
        const int height = size.GetHeight();

        // Outrun palette, kept in one place so the whole suite retunes together.
        const wxColour VOID_BG = AI_COLORS::BG_DARK;  // flat content surface; labels fill with
                                                     // the same colour, so they blend exactly
        const wxColour SKY_TOP(  18,   4,  43 );
        const wxColour SKY_MID(  59,  17,  99 );
        const wxColour SKY_LOW( 139,  30,  91 );
        const wxColour GOLD(    255, 230, 109 );
        const wxColour AMBER(   255, 162,  58 );
        const wxColour CORAL(   255,  95, 109 );
        const wxColour MAGENTA( 255,  46, 136 );
        const wxColour CYAN(      0, 229, 255 );
        const wxColour GRID_MAG( 180,  38, 122 );

        if( width < 10 || height < 10 )
        {
            dc.SetBackground( wxBrush( VOID_BG ) );
            dc.Clear();
            return;
        }

        // Flat base everywhere first, so text contrast never depends on where a control
        // happens to land.
        dc.SetBackground( wxBrush( VOID_BG ) );
        dc.Clear();

        if( !m_showSun && !m_showGrid )
            return;                     // plain surface, used by the settings dialog

        const int centerX = width / 2;

        int sceneH = std::min( SceneBandHeight(), std::max( 60, height / 3 ) );
        const int horizonY = static_cast<int>( sceneH * 0.72f );

        // ------------------------------------------------------------ sky
        for( int y = 0; y < horizonY; y++ )
        {
            const float t = static_cast<float>( y ) / static_cast<float>( horizonY );
            wxColour a, b;
            float u;

            if( t < 0.55f ) { a = SKY_TOP; b = SKY_MID; u = t / 0.55f; }
            else            { a = SKY_MID; b = SKY_LOW; u = ( t - 0.55f ) / 0.45f; }

            dc.SetPen( wxPen( wxColour(
                    static_cast<int>( a.Red()   + ( b.Red()   - a.Red()   ) * u ),
                    static_cast<int>( a.Green() + ( b.Green() - a.Green() ) * u ),
                    static_cast<int>( a.Blue()  + ( b.Blue()  - a.Blue()  ) * u ) ) ) );
            dc.DrawLine( 0, y, width, y );
        }

        // ------------------------------------------------------------ sun
        // Scanline by scanline: a vertical gold to magenta gradient with slits that
        // thicken toward the bottom. That is what reads as synthwave; a radial blend
        // does not.
        if( m_showSun )
        {
            const int sunR = std::max( 28, static_cast<int>( sceneH * 0.58f ) );
            const int sunCY = horizonY - static_cast<int>( sunR * 0.05f );

            for( int dy = -sunR; dy <= sunR; dy++ )
            {
                const int y = sunCY + dy;

                if( y < 0 || y >= horizonY )
                    continue;

                const float d = static_cast<float>( dy + sunR ) / static_cast<float>( 2 * sunR );

                if( d > 0.34f )
                {
                    const int period = std::max( 4, static_cast<int>( 16 - 10 * d ) );
                    const int gap = std::max( 1, static_cast<int>( 1 + 5 * ( d - 0.34f ) ) );

                    if( ( ( y - sunCY ) % period + period ) % period < gap )
                        continue;
                }

                wxColour a, b;
                float u;

                if( d < 0.4f )       { a = GOLD;  b = AMBER;   u = d / 0.4f; }
                else if( d < 0.72f ) { a = AMBER; b = CORAL;   u = ( d - 0.4f ) / 0.32f; }
                else                 { a = CORAL; b = MAGENTA; u = ( d - 0.72f ) / 0.28f; }

                const int halfW = static_cast<int>(
                        std::sqrt( static_cast<float>( sunR * sunR - dy * dy ) ) );

                dc.SetPen( wxPen( wxColour(
                        static_cast<int>( a.Red()   + ( b.Red()   - a.Red()   ) * u ),
                        static_cast<int>( a.Green() + ( b.Green() - a.Green() ) * u ),
                        static_cast<int>( a.Blue()  + ( b.Blue()  - a.Blue()  ) * u ) ) ) );
                dc.DrawLine( centerX - halfW, y, centerX + halfW, y );
            }
        }

        // -------------------------------------------------------- horizon
        dc.SetPen( wxPen( MAGENTA, 3 ) );
        dc.DrawLine( 0, horizonY - 1, width, horizonY - 1 );
        dc.SetPen( wxPen( CYAN, 1 ) );
        dc.DrawLine( 0, horizonY, width, horizonY );

        // ----------------------------------------------------------- grid
        const int gridH = std::max( 0, sceneH - horizonY );

        if( m_showGrid && gridH > 6 )
        {
            for( int i = 1; i <= 9; i++ )
            {
                const float f = static_cast<float>( i ) / 9.0f;
                const int y = horizonY + static_cast<int>( gridH * f * f );

                if( y >= horizonY + gridH )
                    break;

                const int fade = static_cast<int>( 30 + 120 * ( 1.0f - f ) );
                dc.SetPen( wxPen( wxColour( GRID_MAG.Red(), GRID_MAG.Green(),
                                            GRID_MAG.Blue(), fade ), 1 ) );
                dc.DrawLine( 0, y, width, y );
            }

            for( int i = -10; i <= 10; i++ )
            {
                if( i == 0 )
                    continue;

                const int xBottom = centerX + i * ( width / 6 );
                const int fade = std::max( 0, 90 - std::abs( i ) * 7 );

                if( fade <= 8 )
                    continue;

                dc.SetPen( wxPen( wxColour( CYAN.Red(), CYAN.Green(), CYAN.Blue(), fade ), 1 ) );
                dc.DrawLine( centerX, horizonY, xBottom, horizonY + gridH );
            }
        }
    }

    float    m_animPhase;
    bool     m_showGrid;
    bool     m_showSun;
    wxColour m_glowColor;
};

// ============================================================================
// AI_NEON_BUTTON - Modern neon-styled button with glow effects
// ============================================================================
class AI_NEON_BUTTON : public wxPanel
{
public:
    AI_NEON_BUTTON( wxWindow* parent, wxWindowID id, const wxString& label,
                    const wxColour& glowColor = AI_COLORS::NEON_PINK,
                    const wxString& icon = wxEmptyString )
        : wxPanel( parent, id, wxDefaultPosition, wxSize( 150, 44 ), wxFULL_REPAINT_ON_RESIZE ),
          m_label( label ), m_icon( icon ), m_glowColor( glowColor ),
          m_glowIntensity( 0.5f ), m_hovered( false ), m_pressed( false ), m_enabled( true )
    {
        SetBackgroundStyle( wxBG_STYLE_PAINT );
        SetCursor( wxCursor( wxCURSOR_HAND ) );
        Bind( wxEVT_PAINT, &AI_NEON_BUTTON::OnPaint, this );
        Bind( wxEVT_ERASE_BACKGROUND, []( wxEraseEvent& ) {} );
        Bind( wxEVT_ENTER_WINDOW, &AI_NEON_BUTTON::OnMouseEnter, this );
        Bind( wxEVT_LEAVE_WINDOW, &AI_NEON_BUTTON::OnMouseLeave, this );
        Bind( wxEVT_LEFT_DOWN, &AI_NEON_BUTTON::OnMouseDown, this );
        Bind( wxEVT_LEFT_UP, &AI_NEON_BUTTON::OnMouseUp, this );
    }

    void SetGlowIntensity( float intensity ) { m_glowIntensity = intensity; Refresh(); }
    void SetLabel( const wxString& label ) override { m_label = label; Refresh(); }
    wxString GetLabel() const override { return m_label; }
    void SetEnabled( bool enabled ) { m_enabled = enabled; SetCursor( enabled ? wxCURSOR_HAND : wxCURSOR_ARROW ); Refresh(); }
    bool IsEnabled() const { return m_enabled; }
    void SetIcon( const wxString& icon ) { m_icon = icon; Refresh(); }

private:
    void OnPaint( wxPaintEvent& )
    {
        wxBufferedPaintDC dc( this );
        wxSize size = GetClientSize();

        // Background
        dc.SetBrush( wxBrush( wxColour( 20, 8, 45 ) ) );
        dc.SetPen( *wxTRANSPARENT_PEN );
        dc.DrawRoundedRectangle( 0, 0, size.GetWidth(), size.GetHeight(), 6 );

        float intensity = m_enabled ? m_glowIntensity : 0.2f;
        if( m_hovered && m_enabled ) intensity = std::min( 1.0f, intensity + 0.3f );
        if( m_pressed && m_enabled ) intensity = 1.0f;

        // Outer glow layers
        for( int i = 4; i >= 0; i-- )
        {
            int alpha = static_cast<int>( 40 * intensity * ( 5 - i ) / 5.0f );
            dc.SetPen( wxPen( wxColour( m_glowColor.Red(), m_glowColor.Green(), m_glowColor.Blue(), alpha ), 2 ) );
            dc.SetBrush( *wxTRANSPARENT_BRUSH );
            dc.DrawRoundedRectangle( i, i, size.GetWidth() - 2 * i, size.GetHeight() - 2 * i, 6 );
        }

        // Inner border
        int borderAlpha = static_cast<int>( 150 + 105 * intensity );
        dc.SetPen( wxPen( wxColour( m_glowColor.Red(), m_glowColor.Green(), m_glowColor.Blue(), borderAlpha ), 2 ) );
        dc.SetBrush( *wxTRANSPARENT_BRUSH );
        dc.DrawRoundedRectangle( 2, 2, size.GetWidth() - 4, size.GetHeight() - 4, 5 );

        // Text with glow
        wxFont font( 11, wxFONTFAMILY_SWISS, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_BOLD );
        dc.SetFont( font );

        wxString displayText = m_icon.IsEmpty() ? m_label : m_icon + wxT( " " ) + m_label;
        wxSize textSize = dc.GetTextExtent( displayText );
        int textX = ( size.GetWidth() - textSize.GetWidth() ) / 2;
        int textY = ( size.GetHeight() - textSize.GetHeight() ) / 2;

        // Text shadow/glow
        if( m_enabled )
        {
            dc.SetTextForeground( wxColour( m_glowColor.Red(), m_glowColor.Green(), m_glowColor.Blue(), static_cast<int>( 100 * intensity ) ) );
            dc.DrawText( displayText, textX - 1, textY );
            dc.DrawText( displayText, textX + 1, textY );
            dc.DrawText( displayText, textX, textY - 1 );
            dc.DrawText( displayText, textX, textY + 1 );
        }

        dc.SetTextForeground( m_enabled ? AI_COLORS::TEXT_PRIMARY : AI_COLORS::TEXT_MUTED );
        dc.DrawText( displayText, textX, textY );
    }

    void OnMouseEnter( wxMouseEvent& e ) { m_hovered = true; Refresh(); e.Skip(); }
    void OnMouseLeave( wxMouseEvent& e ) { m_hovered = false; m_pressed = false; Refresh(); e.Skip(); }
    void OnMouseDown( wxMouseEvent& e ) { if( m_enabled ) { m_pressed = true; Refresh(); } e.Skip(); }
    void OnMouseUp( wxMouseEvent& e )
    {
        if( m_enabled && m_pressed )
        {
            m_pressed = false;
            Refresh();
            wxCommandEvent evt( wxEVT_BUTTON, GetId() );
            evt.SetEventObject( this );
            ProcessWindowEvent( evt );
        }
        e.Skip();
    }

    wxString  m_label;
    wxString  m_icon;
    wxColour  m_glowColor;
    float     m_glowIntensity;
    bool      m_hovered;
    bool      m_pressed;
    bool      m_enabled;
};

// ============================================================================
// AI_TRANSPARENT_LABEL - True transparency label for Windows
// ============================================================================
class AI_TRANSPARENT_LABEL : public wxWindow
{
public:
    AI_TRANSPARENT_LABEL( wxWindow* parent, wxWindowID id, const wxString& label,
                          const wxPoint& pos = wxDefaultPosition,
                          const wxSize& size = wxDefaultSize )
        // Not wxTRANSPARENT_WINDOW. This label paints an opaque AI_COLORS::BG_DARK
        // surface of its own, which is the exact colour AI_GLOW_PANEL fills its content
        // area with, so transparency buys nothing visible - and it costs correctness. On
        // MSW that style sets WS_EX_TRANSPARENT, whose paint ordering relative to a
        // parent that repaints on a 50 ms animation timer is not dependable: roughly
        // half of a set of captures came back with every heading in the dialog missing,
        // on screen as well as through PrintWindow. Opaque children do not have that
        // problem.
        : wxWindow( parent, id, pos, size ),
          m_label( label ), m_foreground( AI_COLORS::TEXT_PRIMARY )
    {
        m_font = parent->GetFont();
        SetBackgroundStyle( wxBG_STYLE_PAINT );
        Bind( wxEVT_PAINT, &AI_TRANSPARENT_LABEL::OnPaint, this );
        Bind( wxEVT_ERASE_BACKGROUND, []( wxEraseEvent& ) {} );
        InvalidateBestSize();
        SetMinSize( DoGetBestSize() );
    }

    void SetLabel( const wxString& label ) override { m_label = label; InvalidateBestSize(); SetMinSize( DoGetBestSize() ); Refresh(); }
    wxString GetLabel() const override { return m_label; }
    bool SetForegroundColour( const wxColour& col ) override { m_foreground = col; Refresh(); return true; }
    bool SetFont( const wxFont& font ) override { m_font = font; InvalidateBestSize(); SetMinSize( DoGetBestSize() ); Refresh(); return true; }
    wxFont GetFont() const { return m_font; }
    wxSize DoGetBestSize() const override
    {
        wxClientDC dc( const_cast<AI_TRANSPARENT_LABEL*>( this ) );
        dc.SetFont( m_font );
        wxSize textSize = dc.GetTextExtent( m_label );
        return wxSize( textSize.GetWidth() + 4, textSize.GetHeight() + 4 );
    }

private:
    void OnPaint( wxPaintEvent& )
    {
        wxPaintDC dc( this );

        // Paint the surface rather than relying on the parent showing through. A
        // wxTRANSPARENT_WINDOW composites only if the parent happens to repaint
        // underneath first, which is timing-dependent: the same label rendered in one
        // dialog and vanished in another. The content area behind these labels is a
        // single flat colour now, so filling it is exact and always visible.
        dc.SetBackground( wxBrush( AI_COLORS::BG_DARK ) );
        dc.Clear();

        dc.SetBackgroundMode( wxTRANSPARENT );
        dc.SetFont( m_font );
        dc.SetTextForeground( m_foreground );
        dc.DrawText( m_label, 2, 2 );
    }

    wxString m_label;
    wxColour m_foreground;
    wxFont   m_font;
};

// ============================================================================
// AI_SECTION_HEADER - Section divider with label
// ============================================================================
class AI_SECTION_HEADER : public wxPanel
{
public:
    AI_SECTION_HEADER( wxWindow* parent, const wxString& title,
                       const wxColour& accentColor = AI_COLORS::NEON_CYAN )
        : wxPanel( parent ), m_title( title ), m_accentColor( accentColor )
    {
        SetBackgroundStyle( wxBG_STYLE_PAINT );
        SetMinSize( wxSize( -1, 30 ) );
        Bind( wxEVT_PAINT, &AI_SECTION_HEADER::OnPaint, this );
        Bind( wxEVT_ERASE_BACKGROUND, []( wxEraseEvent& ) {} );
    }

private:
    void OnPaint( wxPaintEvent& )
    {
        wxBufferedPaintDC dc( this );
        wxSize size = GetClientSize();

        // Transparent background
        dc.SetBrush( *wxTRANSPARENT_BRUSH );
        dc.SetPen( *wxTRANSPARENT_PEN );
        dc.DrawRectangle( 0, 0, size.GetWidth(), size.GetHeight() );

        // Title
        wxFont font( 10, wxFONTFAMILY_SWISS, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_BOLD );
        dc.SetFont( font );
        dc.SetTextForeground( m_accentColor );
        wxString displayTitle = wxT( "> " ) + m_title;
        wxSize textSize = dc.GetTextExtent( displayTitle );
        dc.DrawText( displayTitle, 0, ( size.GetHeight() - textSize.GetHeight() ) / 2 );

        // Line after text
        int lineY = size.GetHeight() / 2;
        int lineStart = textSize.GetWidth() + 15;
        dc.SetPen( wxPen( wxColour( m_accentColor.Red(), m_accentColor.Green(), m_accentColor.Blue(), 80 ), 1 ) );
        dc.DrawLine( lineStart, lineY, size.GetWidth(), lineY );
    }

    wxString m_title;
    wxColour m_accentColor;
};

// ============================================================================
// AI_PROGRESS_BAR - Animated neon progress bar
// ============================================================================
class AI_PROGRESS_BAR : public wxPanel
{
public:
    AI_PROGRESS_BAR( wxWindow* parent, const wxColour& barColor = AI_COLORS::NEON_CYAN )
        : wxPanel( parent ), m_progress( 0 ), m_barColor( barColor ), m_animPhase( 0.0f ), m_indeterminate( false )
    {
        SetBackgroundStyle( wxBG_STYLE_PAINT );
        SetMinSize( wxSize( -1, 12 ) );
        Bind( wxEVT_PAINT, &AI_PROGRESS_BAR::OnPaint, this );
        Bind( wxEVT_ERASE_BACKGROUND, []( wxEraseEvent& ) {} );
    }

    void SetProgress( int percent ) { m_progress = std::max( 0, std::min( 100, percent ) ); m_indeterminate = false; Refresh(); }
    void SetIndeterminate( bool indeterminate ) { m_indeterminate = indeterminate; Refresh(); }
    void SetAnimationPhase( float phase ) { m_animPhase = phase; if( m_indeterminate ) Refresh(); }

private:
    void OnPaint( wxPaintEvent& )
    {
        wxBufferedPaintDC dc( this );
        wxSize size = GetClientSize();
        int width = size.GetWidth();
        int height = size.GetHeight();

        // Safety check: avoid painting on zero-sized or very small window
        if( width < 10 || height < 4 )
        {
            dc.SetBackground( wxBrush( wxColour( 30, 15, 50 ) ) );
            dc.Clear();
            return;
        }

        // Background track
        dc.SetBrush( wxBrush( wxColour( 30, 15, 50 ) ) );
        dc.SetPen( wxPen( wxColour( 60, 30, 90 ), 1 ) );
        dc.DrawRoundedRectangle( 0, 0, width, height, 4 );

        int barWidth;
        int barX = 2;

        if( m_indeterminate )
        {
            // Animated sliding bar
            barWidth = std::max( 1, width / 3 );
            float cycle = fmod( m_animPhase, 6.28318f ) / 6.28318f;
            int slideRange = std::max( 1, width - barWidth );
            barX = static_cast<int>( cycle * slideRange );
        }
        else
        {
            barWidth = static_cast<int>( ( width - 4 ) * m_progress / 100.0f );
        }

        if( barWidth > 0 )
        {
            // Gradient fill - protect against division by zero
            int safeBarWidth = std::max( 1, barWidth );
            for( int x = 0; x < barWidth; x++ )
            {
                float ratio = static_cast<float>( x ) / static_cast<float>( safeBarWidth );
                int alpha = 180 + static_cast<int>( 75 * ratio );
                dc.SetPen( wxPen( wxColour( m_barColor.Red(), m_barColor.Green(), m_barColor.Blue(), alpha ) ) );
                dc.DrawLine( barX + x, 2, barX + x, height - 2 );
            }

            // Glow effect
            dc.SetPen( wxPen( wxColour( m_barColor.Red(), m_barColor.Green(), m_barColor.Blue(), 100 ), 1 ) );
            dc.SetBrush( *wxTRANSPARENT_BRUSH );
            dc.DrawRoundedRectangle( barX, 1, barWidth, height - 2, 3 );
        }
    }

    int       m_progress;
    wxColour  m_barColor;
    float     m_animPhase;
    bool      m_indeterminate;
};

// ============================================================================
// AI_STATUS_INDICATOR - Status badge with icon
// ============================================================================
class AI_STATUS_INDICATOR : public wxPanel
{
public:
    enum Status { READY, WORKING, SUCCESS, WARNING, ERROR_STATUS };

    AI_STATUS_INDICATOR( wxWindow* parent )
        : wxPanel( parent ), m_status( READY ), m_statusText( wxT( "READY" ) ), m_animPhase( 0.0f )
    {
        SetBackgroundStyle( wxBG_STYLE_PAINT );
        SetMinSize( wxSize( 200, 26 ) );
        Bind( wxEVT_PAINT, &AI_STATUS_INDICATOR::OnPaint, this );
        Bind( wxEVT_ERASE_BACKGROUND, []( wxEraseEvent& ) {} );
    }

    void SetStatus( Status status, const wxString& text = wxEmptyString )
    {
        m_status = status;
        if( !text.IsEmpty() ) m_statusText = text;
        else
        {
            switch( status )
            {
                case READY: m_statusText = wxT( "READY" ); break;
                case WORKING: m_statusText = wxT( "PROCESSING..." ); break;
                case SUCCESS: m_statusText = wxT( "COMPLETE" ); break;
                case WARNING: m_statusText = wxT( "WARNING" ); break;
                case ERROR_STATUS: m_statusText = wxT( "ERROR" ); break;
            }
        }
        Refresh();
    }

    void SetAnimationPhase( float phase ) { m_animPhase = phase; if( m_status == WORKING ) Refresh(); }

private:
    void OnPaint( wxPaintEvent& )
    {
        wxBufferedPaintDC dc( this );
        wxSize size = GetClientSize();
        int width = size.GetWidth();
        int height = size.GetHeight();

        // Safety check: avoid painting on zero-sized or very small window
        if( width < 10 || height < 10 )
        {
            dc.SetBackground( wxBrush( wxColour( 20, 10, 40 ) ) );
            dc.Clear();
            return;
        }

        // Background
        dc.SetBrush( wxBrush( wxColour( 20, 10, 40, 180 ) ) );
        dc.SetPen( *wxTRANSPARENT_PEN );
        dc.DrawRoundedRectangle( 0, 0, width, height, 4 );

        wxColour statusColor;
        wxString icon;

        switch( m_status )
        {
            case READY:
                statusColor = AI_COLORS::STATUS_INFO;
                icon = wxT( "\u25CF" ); // Filled circle
                break;
            case WORKING:
            {
                statusColor = AI_COLORS::NEON_CYAN;
                int frame = static_cast<int>( m_animPhase * 2 ) % 4;
                const wxString spinChars[] = { wxT( "\u25DC" ), wxT( "\u25DD" ), wxT( "\u25DE" ), wxT( "\u25DF" ) };
                icon = spinChars[frame];
                break;
            }
            case SUCCESS:
                statusColor = AI_COLORS::STATUS_OK;
                icon = wxT( "\u2713" ); // Checkmark
                break;
            case WARNING:
                statusColor = AI_COLORS::STATUS_WARN;
                icon = wxT( "\u26A0" ); // Warning triangle
                break;
            case ERROR_STATUS:
                statusColor = AI_COLORS::STATUS_ERROR;
                icon = wxT( "\u2717" ); // X mark
                break;
        }

        // Border glow
        dc.SetPen( wxPen( statusColor, 1 ) );
        dc.SetBrush( *wxTRANSPARENT_BRUSH );
        dc.DrawRoundedRectangle( 0, 0, width, height, 4 );

        // Icon and text
        wxFont font( 10, wxFONTFAMILY_SWISS, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_BOLD );
        dc.SetFont( font );
        dc.SetTextForeground( statusColor );

        wxString display = wxT( "[ " ) + icon + wxT( " " ) + m_statusText + wxT( " ]" );
        wxSize textSize = dc.GetTextExtent( display );
        dc.DrawText( display, ( width - textSize.GetWidth() ) / 2,
                    ( height - textSize.GetHeight() ) / 2 );
    }

    Status    m_status;
    wxString  m_statusText;
    float     m_animPhase;
};

// ============================================================================
// AI_CARD_PANEL - Elevated card container
// ============================================================================
class AI_CARD_PANEL : public wxPanel
{
public:
    AI_CARD_PANEL( wxWindow* parent, const wxString& title = wxEmptyString,
                   const wxColour& borderColor = AI_COLORS::NEON_PURPLE )
        : wxPanel( parent ), m_title( title ), m_borderColor( borderColor )
    {
        SetBackgroundStyle( wxBG_STYLE_PAINT );
        Bind( wxEVT_PAINT, &AI_CARD_PANEL::OnPaint, this );
        Bind( wxEVT_ERASE_BACKGROUND, []( wxEraseEvent& ) {} );
    }

private:
    void OnPaint( wxPaintEvent& )
    {
        wxBufferedPaintDC dc( this );
        wxSize size = GetClientSize();
        int width = size.GetWidth();
        int height = size.GetHeight();

        // Safety check: avoid painting on zero-sized or very small window
        if( width < 10 || height < 10 )
        {
            dc.SetBackground( wxBrush( wxColour( 18, 8, 38 ) ) );
            dc.Clear();
            return;
        }

        // Card background with subtle gradient
        dc.SetBrush( wxBrush( wxColour( 18, 8, 38 ) ) );
        dc.SetPen( *wxTRANSPARENT_PEN );
        dc.DrawRoundedRectangle( 0, 0, width, height, 8 );

        // Border glow
        for( int i = 2; i >= 0; i-- )
        {
            int alpha = 40 - i * 12;
            dc.SetPen( wxPen( wxColour( m_borderColor.Red(), m_borderColor.Green(), m_borderColor.Blue(), alpha ), 1 ) );
            dc.SetBrush( *wxTRANSPARENT_BRUSH );
            dc.DrawRoundedRectangle( i, i, width - 2 * i, height - 2 * i, 8 - i );
        }

        // Title bar if specified
        if( !m_title.IsEmpty() )
        {
            dc.SetPen( wxPen( wxColour( m_borderColor.Red(), m_borderColor.Green(), m_borderColor.Blue(), 60 ), 1 ) );
            dc.DrawLine( 10, 32, width - 10, 32 );

            wxFont font( 10, wxFONTFAMILY_SWISS, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_BOLD );
            dc.SetFont( font );
            dc.SetTextForeground( m_borderColor );
            dc.DrawText( m_title, 12, 8 );
        }
    }

    wxString m_title;
    wxColour m_borderColor;
};

// ============================================================================
// HELPER FUNCTIONS
// ============================================================================
namespace AI_UI
{
    // Create a styled text control for the synthwave theme
    inline wxTextCtrl* CreateStyledTextCtrl( wxWindow* parent, long style = 0, int height = -1 )
    {
        wxTextCtrl* ctrl = new wxTextCtrl( parent, wxID_ANY, wxEmptyString, wxDefaultPosition,
                                           wxSize( -1, height ), style | wxBORDER_SIMPLE );
        ctrl->SetBackgroundColour( wxColour( 12, 4, 25 ) );
        ctrl->SetForegroundColour( AI_COLORS::NEON_CYAN );

        wxFont font( 10, wxFONTFAMILY_TELETYPE, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_NORMAL );
        ctrl->SetFont( font );

        return ctrl;
    }

    // Create a styled choice control
    inline wxChoice* CreateStyledChoice( wxWindow* parent, int width = 150 )
    {
        wxChoice* ctrl = new wxChoice( parent, wxID_ANY, wxDefaultPosition, wxSize( width, -1 ) );
        ctrl->SetBackgroundColour( wxColour( 20, 8, 40 ) );
        ctrl->SetForegroundColour( AI_COLORS::NEON_CYAN );
        return ctrl;
    }

    // Create a styled list control
    inline wxListCtrl* CreateStyledListCtrl( wxWindow* parent, int height = 150 )
    {
        wxListCtrl* ctrl = new wxListCtrl( parent, wxID_ANY, wxDefaultPosition, wxSize( -1, height ),
                                           wxLC_REPORT | wxLC_SINGLE_SEL | wxBORDER_SIMPLE );
        ctrl->SetBackgroundColour( wxColour( 12, 4, 25 ) );
        ctrl->SetForegroundColour( AI_COLORS::NEON_GREEN );
        return ctrl;
    }
}

#endif // AI_UI_COMPONENTS_H
