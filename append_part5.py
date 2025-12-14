#!/usr/bin/env python3
content = '''

wxString DIALOG_ASK_GEMINI::CaptureSchematicImage()
{
    SCH_SCREEN* screen = m_parent->GetScreen();
    if( !screen ) return wxEmptyString;

    wxRect drawArea;
    VECTOR2I pageSize = m_parent->GetPageSizeIU();
    drawArea.SetSize( wxSize( pageSize.x, pageSize.y ) );

    double ppi = 150;
    double inch2Iu = 1000.0 * schIUScale.IU_PER_MILS;
    double scale = ppi / inch2Iu;
    wxSize dcsize = drawArea.GetSize();

    int maxdim = std::max( dcsize.x, dcsize.y );
    const int maxbitmapsize = 2000;
    while( int( maxdim * scale ) > maxbitmapsize ) { ppi = ppi / 1.5; scale = ppi / inch2Iu; }

    dcsize.x *= scale;
    dcsize.y *= scale;

    VECTOR2I tmp_startvisu = screen->m_StartVisu;
    VECTOR2I old_org = screen->m_DrawOrg;
    screen->m_DrawOrg.x = screen->m_DrawOrg.y = 0;
    screen->m_StartVisu.x = screen->m_StartVisu.y = 0;

    wxMemoryDC dc;
    wxBitmap image( dcsize );
    dc.SelectObject( image );
    dc.SetBackground( *wxWHITE_BRUSH );
    dc.Clear();

    GRResetPenAndBrush( &dc );
    GRForceBlackPen( false );
    dc.SetUserScale( scale, scale );

    SCH_RENDER_SETTINGS* cfg = m_parent->GetRenderSettings();
    cfg->SetPrintDC( &dc );
    cfg->SetLayerColor( LAYER_DRAWINGSHEET, cfg->GetLayerColor( LAYER_SCHEMATIC_DRAWINGSHEET ) );
    m_parent->PrintPage( cfg );

    dc.SelectObject( wxNullBitmap );
    screen->m_DrawOrg = old_org;
    screen->m_StartVisu = tmp_startvisu;
    GRForceBlackPen( false );

    wxImage img = image.ConvertToImage();
    wxMemoryOutputStream memStream;
    img.SaveFile( memStream, wxBITMAP_TYPE_PNG );

    wxMemoryInputStream inStream( memStream );
    size_t size = memStream.GetSize();
    wxMemoryBuffer buffer( size );
    inStream.Read( buffer.GetData(), size );
    buffer.SetDataLen( size );

    return wxBase64Encode( buffer );
}
'''
import os
path = os.path.join(os.path.dirname(__file__), 'kicad-source', 'eeschema', 'dialogs', 'dialog_ask_gemini.cpp')
with open(path, 'a') as f:
    f.write(content)
print('Part 5 done')
