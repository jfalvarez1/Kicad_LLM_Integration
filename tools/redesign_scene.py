"""Replace SYNTHWAVE_PANEL::OnPaint with a redesigned outrun scene.

Two problems with the original. It painted the sunset across the whole panel, so labels
and controls sat on bright orange and became hard to read - decoration was costing
legibility. And the sun was a flat radial blend rather than the vertical gold-to-magenta
gradient with widening slits that the style is actually known for.

The scene is now a band across the top. Everything below it is flat near-black, which is
what text needs, and the aesthetic lands where it is decorative rather than where it is in
the way.

Locates the function by its signature and its matching closing brace, verifies the span
before touching anything, and writes nothing if the boundaries do not look right.
"""
import io
import os
import sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TARGET = os.path.join(REPO, "integration", "files", "eeschema", "dialogs",
                      "dialog_ask_gemini.cpp")

SIG = "void SYNTHWAVE_PANEL::OnPaint( wxPaintEvent& aEvent )"

NEW = r'''void SYNTHWAVE_PANEL::OnPaint( wxPaintEvent& aEvent )
{
    wxBufferedPaintDC dc( this );
    const wxSize size = GetClientSize();
    const int width = size.GetWidth();
    const int height = size.GetHeight();

    // Outrun palette. Kept together so the whole dialog can be retuned from one place.
    const wxColour VOID_BG(  11,   1,  22 );   // content background - deliberately flat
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

    // Flat base first: everything outside the scene band is a calm dark surface, so text
    // contrast never depends on where a control happens to land.
    dc.SetBackground( wxBrush( VOID_BG ) );
    dc.Clear();

    const int centerX = width / 2;

    // The decorative band. Capped so the scene does not grow into the reading area when
    // the dialog is made taller - resizing should give space to the answer, not the art.
    int sceneH = static_cast<int>( height * 0.24f );
    sceneH = std::max( 110, std::min( sceneH, 190 ) );
    const int horizonY = sceneH;

    // ---------------------------------------------------------------- sky
    for( int y = 0; y < horizonY; y++ )
    {
        const float t = static_cast<float>( y ) / static_cast<float>( horizonY );
        wxColour a, b;
        float u;

        if( t < 0.55f )
        {
            a = SKY_TOP; b = SKY_MID; u = t / 0.55f;
        }
        else
        {
            a = SKY_MID; b = SKY_LOW; u = ( t - 0.55f ) / 0.45f;
        }

        dc.SetPen( wxPen( wxColour(
                static_cast<int>( a.Red()   + ( b.Red()   - a.Red()   ) * u ),
                static_cast<int>( a.Green() + ( b.Green() - a.Green() ) * u ),
                static_cast<int>( a.Blue()  + ( b.Blue()  - a.Blue()  ) * u ) ) ) );
        dc.DrawLine( 0, y, width, y );
    }

    // ---------------------------------------------------------------- sun
    // Drawn scanline by scanline: a vertical gold -> magenta gradient with horizontal
    // slits that thicken toward the bottom. That gradient and those widening slits are
    // what actually reads as "synthwave"; a radial blend does not.
    const int sunR = std::max( 24, static_cast<int>( sceneH * 0.72f ) );
    const int sunCY = horizonY - static_cast<int>( sunR * 0.10f );

    for( int dy = -sunR; dy <= sunR; dy++ )
    {
        const int y = sunCY + dy;

        if( y < 0 || y >= horizonY )
            continue;                       // clipped by the horizon, never below it

        const float d = static_cast<float>( dy + sunR ) / static_cast<float>( 2 * sunR );

        // Slits: none across the top third, then progressively taller gaps.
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

    // ------------------------------------------------------------- horizon
    dc.SetPen( wxPen( MAGENTA, 3 ) );
    dc.DrawLine( 0, horizonY - 1, width, horizonY - 1 );
    dc.SetPen( wxPen( CYAN, 1 ) );
    dc.DrawLine( 0, horizonY, width, horizonY );

    // ---------------------------------------------------------------- grid
    // A shallow perspective grid that fades out well before the content starts.
    const int gridH = std::min( static_cast<int>( sceneH * 0.55f ), height - horizonY );

    if( gridH > 6 )
    {
        // Receding horizontals: exponential spacing reads as distance.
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

        // Converging verticals, all meeting at the vanishing point.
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

        // Fade the grid into the flat background rather than cutting it off.
        for( int y = horizonY + gridH / 2; y < horizonY + gridH; y++ )
        {
            const float t = static_cast<float>( y - ( horizonY + gridH / 2 ) )
                            / static_cast<float>( std::max( 1, gridH / 2 ) );
            dc.SetPen( wxPen( wxColour( VOID_BG.Red(), VOID_BG.Green(), VOID_BG.Blue(),
                                        static_cast<int>( 255 * t ) ) ) );
            dc.DrawLine( 0, y, width, y );
        }
    }
}
'''


def main():
    with io.open(TARGET, encoding="utf-8", newline="") as fh:
        raw = fh.read()

    crlf = "\r\n" in raw
    text = raw.replace("\r\n", "\n")

    start = text.find(SIG)
    if start == -1:
        print("could not find OnPaint signature")
        return 1

    # Walk to the brace that closes the function.
    brace = text.find("{", start)
    depth = 0
    end = -1
    for i in range(brace, len(text)):
        if text[i] == "{":
            depth += 1
        elif text[i] == "}":
            depth -= 1
            if depth == 0:
                end = i
                break

    if end == -1:
        print("could not find the closing brace")
        return 1

    old = text[start:end + 1]
    if "wxBufferedPaintDC" not in old or len(old) < 400:
        print("extracted span does not look like OnPaint (%d chars)" % len(old))
        return 1

    print("replacing %d chars of OnPaint with %d chars" % (len(old), len(NEW)))
    text = text[:start] + NEW.rstrip("\n") + text[end + 1:]

    with io.open(TARGET, "w", encoding="utf-8", newline="") as fh:
        fh.write(text.replace("\n", "\r\n") if crlf else text)

    print("done")
    return 0


if __name__ == "__main__":
    sys.exit(main())
