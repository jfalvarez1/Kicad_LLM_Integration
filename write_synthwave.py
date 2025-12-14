#!/usr/bin/env python3
content = '''/*
 * KiCad Gemini Dialog - Synthwave Theme
 * Copyright The KiCad Developers, see AUTHORS.txt for contributors.
 * GNU GPL v2 or later
 */

#include <dialogs/dialog_ask_gemini.h>
#include <sch_edit_frame.h>
#include <schematic.h>
#include <sch_screen.h>
#include <sch_symbol.h>
#include <sch_sheet.h>
#include <sch_line.h>
#include <sch_label.h>
#include <sch_text.h>
#include <sch_pin.h>
#include <connection_graph.h>
#include <wx/msgdlg.h>
#include <wx/url.h>
#include <wx/sstream.h>
#include <wx/protocol/http.h>
#include <wx/wfstream.h>
#include <wx/mstream.h>
#include <wx/base64.h>
#include <wx/dcmemory.h>
#include <wx/image.h>
#include <wx/graphics.h>
#include <curl/curl.h>
#include <nlohmann/json.hpp>
#include <cstdlib>
#include <cmath>
#include <gal/graphics_abstraction_layer.h>
#include <sch_render_settings.h>
#include <gr_basic.h>
#include <base_screen.h>
#include <sch_painter.h>
#include <advanced_config.h>
#include <eeschema_settings.h>
#include <printing/sch_printout.h>

using json = nlohmann::json;

const wxColour DIALOG_ASK_GEMINI::SYNTH_BG_DARK( 13, 2, 33 );
const wxColour DIALOG_ASK_GEMINI::SYNTH_BG_MID( 25, 10, 56 );
const wxColour DIALOG_ASK_GEMINI::SYNTH_PINK( 255, 41, 117 );
const wxColour DIALOG_ASK_GEMINI::SYNTH_CYAN( 0, 255, 255 );
const wxColour DIALOG_ASK_GEMINI::SYNTH_PURPLE( 157, 78, 221 );
const wxColour DIALOG_ASK_GEMINI::SYNTH_YELLOW( 255, 230, 109 );
const wxColour DIALOG_ASK_GEMINI::SYNTH_TEXT( 255, 255, 255 );

const wxString DIALOG_ASK_GEMINI::GEMINI_API_KEY = wxT( "REDACTED_REVOKED_KEY" );

static size_t WriteCallback( void* contents, size_t size, size_t nmemb, std::string* userp )
{
    userp->append( static_cast<char*>( contents ), size * nmemb );
    return size * nmemb;
}
'''
import os
path = os.path.join(os.path.dirname(__file__), 'kicad-source', 'eeschema', 'dialogs', 'dialog_ask_gemini.cpp')
with open(path, 'w') as f:
    f.write(content)
print(f'Part 1 done, wrote to {path}')
