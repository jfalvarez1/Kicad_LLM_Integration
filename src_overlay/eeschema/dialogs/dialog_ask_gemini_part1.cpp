/*
 * This program source code file is part of KiCad, a free EDA CAD application.
 *
 * Copyright The KiCad Developers, see AUTHORS.txt for contributors.
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, you may find one here:
 * http://www.gnu.org/licenses/old-licenses/gpl-2.0.html
 * or you may search the http://www.gnu.org website for the version 2 license,
 * or you may write to the Free Software Foundation, Inc.,
 * 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA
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

// Synthwave color palette
const wxColour DIALOG_ASK_GEMINI::SYNTH_BG_DARK( 13, 2, 33 );
const wxColour DIALOG_ASK_GEMINI::SYNTH_BG_MID( 25, 10, 56 );
const wxColour DIALOG_ASK_GEMINI::SYNTH_PINK( 255, 41, 117 );
const wxColour DIALOG_ASK_GEMINI::SYNTH_CYAN( 0, 255, 255 );
const wxColour DIALOG_ASK_GEMINI::SYNTH_PURPLE( 157, 78, 221 );
const wxColour DIALOG_ASK_GEMINI::SYNTH_YELLOW( 255, 230, 109 );
const wxColour DIALOG_ASK_GEMINI::SYNTH_TEXT( 255, 255, 255 );

static size_t WriteCallback( void* contents, size_t size, size_t nmemb, std::string* userp )
{
    userp->append( static_cast<char*>( contents ), size * nmemb );
    return size * nmemb;
}
