"""Make AI_GLOW_PANEL the one synthwave background, and point every dialog at it.

There were five near-identical painted panels - SYNTHWAVE_PANEL, BOM_, REV_, DOC_ and
PWR_SYNTHWAVE_PANEL - about 600 lines of duplicated scenery. Redesigning the Ask dialog
therefore fixed one of five, and the other four kept painting a sunset across the whole
panel, which is what put labels on bright orange and half-hid the sun behind controls.

This replaces AI_GLOW_PANEL's paint with the redesigned band scene, repoints all five
dialogs at it, and deletes the duplicates. One implementation, one look.

Every edit asserts its match count; nothing is written unless all of them apply.
"""
import io
import os
import re
import sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DLG = os.path.join(REPO, "integration", "files", "eeschema", "dialogs")
HEADER = os.path.join(DLG, "ai_ui_components.h")

NEW_PANEL = r'''class AI_GLOW_PANEL : public wxPanel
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
        const wxColour VOID_BG(  11,   1,  22 );   // content background, deliberately flat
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
};'''


def brace_span(text, start):
    """Return (start, end) of the class body starting at `start`, brace-matched."""
    brace = text.find("{", start)
    depth = 0
    for i in range(brace, len(text)):
        if text[i] == "{":
            depth += 1
        elif text[i] == "}":
            depth -= 1
            if depth == 0:
                # include the trailing ';'
                j = text.find(";", i)
                return start, (j + 1 if j != -1 and j - i < 4 else i + 1)
    return None


def read(path):
    with io.open(path, encoding="utf-8", newline="") as fh:
        raw = fh.read()
    return raw, ("\r\n" in raw), raw.replace("\r\n", "\n")


def write(path, text, crlf):
    with io.open(path, "w", encoding="utf-8", newline="") as fh:
        fh.write(text.replace("\n", "\r\n") if crlf else text)


DIALOGS = {
    "dialog_ask_gemini.cpp": "SYNTHWAVE_PANEL",
    "dialog_bom_optimizer.cpp": "BOM_SYNTHWAVE_PANEL",
    "dialog_design_review.cpp": "REV_SYNTHWAVE_PANEL",
    "dialog_doc_generator.cpp": "DOC_SYNTHWAVE_PANEL",
    "dialog_power_analysis.cpp": "PWR_SYNTHWAVE_PANEL",
}


def main():
    staged = {}
    problems = []

    # ---- 1. the shared panel
    raw, crlf, text = read(HEADER)
    if "SceneBandHeight" in text:
        print("  --   ai_ui_components.h already unified")
    else:
        i = text.find("class AI_GLOW_PANEL : public wxPanel")
        if i == -1:
            problems.append("AI_GLOW_PANEL not found in the header")
        else:
            span = brace_span(text, i)
            if not span:
                problems.append("could not brace-match AI_GLOW_PANEL")
            else:
                text = text[:span[0]] + NEW_PANEL + text[span[1]:]
                staged[HEADER] = (text, crlf)
                print("  ok   ai_ui_components.h  AI_GLOW_PANEL redesigned")

    # ---- 2. each dialog
    for name, cls in DIALOGS.items():
        path = os.path.join(DLG, name)
        raw, crlf, text = read(path)

        if "new AI_GLOW_PANEL(" in text:
            print("  --   %-28s already repointed" % name)
            continue

        n_new = len(re.findall(r"new\s+%s\s*\(\s*this\s*\)" % cls, text))
        if n_new != 1:
            problems.append("%s: expected 1 `new %s( this )`, found %d" % (name, cls, n_new))
            continue

        text = re.sub(r"new\s+%s\s*\(\s*this\s*\)" % cls,
                      "new AI_GLOW_PANEL( this, true, true )", text)
        text = text.replace("dynamic_cast<%s*>" % cls, "dynamic_cast<AI_GLOW_PANEL*>")

        # drop the now-unused duplicate class
        j = text.find("class %s" % cls)
        if j != -1:
            span = brace_span(text, j)
            if span:
                text = text[:span[0]] + text[span[1]:]

        staged[path] = (text, crlf)
        print("  ok   %-28s -> AI_GLOW_PANEL, %s removed" % (name, cls))

    if problems:
        print()
        print("NOT WRITING - %d problem(s):" % len(problems))
        for p in problems:
            print("  ! %s" % p)
        return 1

    for path, (text, crlf) in staged.items():
        write(path, text, crlf)

    print()
    print("rewrote %d file(s)" % len(staged))
    return 0


if __name__ == "__main__":
    sys.exit(main())
