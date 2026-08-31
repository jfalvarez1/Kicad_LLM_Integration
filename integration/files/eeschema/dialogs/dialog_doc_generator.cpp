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
 */

#include <dialogs/dialog_doc_generator.h>
#include <dialogs/panel_ai_provider.h>
#include <dialogs/panel_ai_context.h>
#include <sch_edit_frame.h>
#include <printing/sch_printout.h>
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
#include <wx/app.h>
#include <wx/filedlg.h>
#include <wx/clipbrd.h>
#include <wx/wfstream.h>
#include <wx/mstream.h>
#include <wx/base64.h>
#include <wx/dcmemory.h>
#include <wx/dcbuffer.h>
#include <wx/dcclient.h>
#include <wx/image.h>
#include <wx/timer.h>
#include <ai/ai_provider.h>
#include <gal/graphics_abstraction_layer.h>
#include <sch_render_settings.h>
#include <gr_basic.h>
#include <sch_painter.h>
#include <cmath>
#include <thread>
#include <ai/ai_context.h>

// Synthwave colors
static const wxColour DOC_DARK( 15, 5, 30 );
static const wxColour DOC_PURPLE( 139, 0, 255 );
static const wxColour DOC_PINK( 255, 0, 128 );
static const wxColour DOC_CYAN( 0, 255, 255 );
static const wxColour DOC_YELLOW( 255, 255, 0 );
static const wxColour DOC_GREEN( 0, 255, 100 );
static const wxColour DOC_MAGENTA( 255, 0, 255 );
static const wxColour DOC_GRID( 40, 20, 60 );

// Custom synthwave panel with animated gradient
class DOC_SYNTHWAVE_PANEL : public wxPanel
{
public:
    DOC_SYNTHWAVE_PANEL( wxWindow* parent ) : wxPanel( parent ), m_animPhase( 0.0f )
    {
        SetBackgroundStyle( wxBG_STYLE_PAINT );
        Bind( wxEVT_PAINT, &DOC_SYNTHWAVE_PANEL::OnPaint, this );
    }

    void SetAnimationPhase( float phase ) { m_animPhase = phase; Refresh(); }

private:
    void OnPaint( wxPaintEvent& evt )
    {
        wxPaintDC dc( this );
        wxSize size = GetSize();
        int width = size.GetWidth();
        int height = size.GetHeight();
        int centerX = width / 2;

        // Horizon line at 55% from top
        int horizonY = (int)( height * 0.55f );

        // Sky gradient - deep purple to sunset colors
        for( int y = 0; y < horizonY; y++ )
        {
            float ratio = (float)y / (float)horizonY;
            int r, g, b;
            if( ratio < 0.4f )
            {
                float t = ratio / 0.4f;
                r = (int)( 13 + ( 80 - 13 ) * t );
                g = (int)( 2 + ( 10 - 2 ) * t );
                b = (int)( 33 + ( 90 - 33 ) * t );
            }
            else if( ratio < 0.7f )
            {
                float t = ( ratio - 0.4f ) / 0.3f;
                r = (int)( 80 + ( 255 - 80 ) * t );
                g = (int)( 10 + ( 80 - 10 ) * t );
                b = (int)( 90 + ( 120 - 90 ) * t );
            }
            else
            {
                float t = ( ratio - 0.7f ) / 0.3f;
                r = 255;
                g = (int)( 80 + ( 180 - 80 ) * t );
                b = (int)( 120 + ( 50 - 120 ) * t );
            }
            dc.SetPen( wxPen( wxColour( r, g, b ) ) );
            dc.DrawLine( 0, y, width, y );
        }

        // Large sunset sun
        int sunRadius = (int)( std::min( width, height ) * 0.25f );
        int sunCenterY = horizonY + sunRadius / 4;

        // Sun outer glow
        for( int r = sunRadius + 60; r > sunRadius; r -= 3 )
        {
            int alpha = (int)( 40 * ( 1.0f - (float)( r - sunRadius ) / 60.0f ) );
            dc.SetBrush( *wxTRANSPARENT_BRUSH );
            dc.SetPen( wxPen( wxColour( 255, 200, 100, alpha ), 2 ) );
            dc.DrawCircle( centerX, sunCenterY, r );
        }

        // Sun body gradient
        for( int r = sunRadius; r > 0; r -= 2 )
        {
            float sunRatio = (float)r / (float)sunRadius;
            int sr = 255;
            int sg = (int)( 220 - 140 * ( 1.0f - sunRatio ) );
            int sb = (int)( 80 * sunRatio );
            dc.SetBrush( wxBrush( wxColour( sr, sg, sb ) ) );
            dc.SetPen( *wxTRANSPARENT_PEN );
            dc.DrawCircle( centerX, sunCenterY, r );
        }

        // Sun stripes
        dc.SetPen( wxPen( wxColour( 13, 2, 33 ), 4 ) );
        int numStripes = 6;
        int stripeSpacing = sunRadius / ( numStripes + 1 );
        for( int i = 1; i <= numStripes; i++ )
        {
            int stripeY = sunCenterY - sunRadius + i * stripeSpacing * 2;
            if( stripeY > sunCenterY - sunRadius && stripeY < horizonY )
            {
                int dy = abs( stripeY - sunCenterY );
                if( dy < sunRadius )
                {
                    int halfWidth = (int)sqrt( (float)( sunRadius * sunRadius - dy * dy ) );
                    dc.DrawLine( centerX - halfWidth, stripeY, centerX + halfWidth, stripeY );
                }
            }
        }

        // Ground gradient
        for( int y = horizonY; y < height; y++ )
        {
            float ratio = (float)( y - horizonY ) / (float)( height - horizonY );
            int r = (int)( 40 - 30 * ratio );
            int g = (int)( 10 - 8 * ratio );
            int b = (int)( 60 - 40 * ratio );
            dc.SetPen( wxPen( wxColour( r, g, b ) ) );
            dc.DrawLine( 0, y, width, y );
        }

        // Static horizontal grid lines
        for( int i = 1; i <= 15; i++ )
        {
            float perspectiveFactor = (float)i / 15.0f;
            float expFactor = perspectiveFactor * perspectiveFactor;
            int y = horizonY + (int)( ( height - horizonY ) * expFactor );
            if( y < height )
            {
                int alpha = (int)( 30 + 100 * expFactor );
                dc.SetPen( wxPen( wxColour( 255, 41, 117, alpha ), 1 ) );
                dc.DrawLine( 0, y, width, y );
            }
        }

        // Static vertical grid lines
        int numVerticals = 20;
        for( int i = -numVerticals / 2; i <= numVerticals / 2; i++ )
        {
            int bottomX = centerX + i * ( width / numVerticals );
            if( i != 0 )
            {
                int alpha = 50 - abs( i ) * 2;
                if( alpha > 10 )
                {
                    dc.SetPen( wxPen( wxColour( 0, 255, 255, alpha ), 1 ) );
                    dc.DrawLine( centerX, horizonY, bottomX, height );
                }
            }
        }

        // Horizon glow
        for( int i = 3; i >= 0; i-- )
        {
            int alpha = 40 + ( 3 - i ) * 30;
            dc.SetPen( wxPen( wxColour( 255, 100, 200, alpha ), i + 1 ) );
            dc.DrawLine( 0, horizonY + i, width, horizonY + i );
        }
    }

    float m_animPhase;
};

// Transparent label class for true Windows transparency
class DOC_SYNTH_LABEL : public wxWindow
{
public:
    DOC_SYNTH_LABEL( wxWindow* parent, wxWindowID id, const wxString& label,
                     const wxPoint& pos = wxDefaultPosition, const wxSize& size = wxDefaultSize )
        : wxWindow( parent, id, pos, size, wxTRANSPARENT_WINDOW ),
          m_label( label ), m_foreground( *wxWHITE )
    {
        m_font = parent->GetFont();
        SetBackgroundStyle( wxBG_STYLE_PAINT );
        Bind( wxEVT_PAINT, &DOC_SYNTH_LABEL::OnPaint, this );
        Bind( wxEVT_ERASE_BACKGROUND, &DOC_SYNTH_LABEL::OnEraseBackground, this );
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
        wxClientDC dc( const_cast<DOC_SYNTH_LABEL*>( this ) );
        dc.SetFont( m_font );
        wxSize textSize = dc.GetTextExtent( m_label );
        return wxSize( textSize.GetWidth() + 4, textSize.GetHeight() + 4 );
    }

private:
    void OnPaint( wxPaintEvent& evt )
    {
        wxPaintDC dc( this );
        dc.SetBackgroundMode( wxTRANSPARENT );
        dc.SetFont( m_font );
        dc.SetTextForeground( m_foreground );
        dc.DrawText( m_label, 2, 2 );
    }
    void OnEraseBackground( wxEraseEvent& ) { /* Do nothing - key for transparency */ }

    wxString m_label;
    wxColour m_foreground;
    wxFont   m_font;
};

// Custom transparent checkbox for synthwave theme
class DOC_SYNTH_CHECKBOX : public wxWindow
{
public:
    DOC_SYNTH_CHECKBOX( wxWindow* parent, wxWindowID id, const wxString& label,
                        const wxPoint& pos = wxDefaultPosition, const wxSize& size = wxDefaultSize )
        : wxWindow( parent, id, pos, size, wxTRANSPARENT_WINDOW ),
          m_label( label ), m_checked( false ), m_foreground( wxColour( 0, 255, 255 ) )
    {
        m_font = parent->GetFont();
        SetBackgroundStyle( wxBG_STYLE_PAINT );
        Bind( wxEVT_PAINT, &DOC_SYNTH_CHECKBOX::OnPaint, this );
        Bind( wxEVT_ERASE_BACKGROUND, &DOC_SYNTH_CHECKBOX::OnEraseBackground, this );
        Bind( wxEVT_LEFT_DOWN, &DOC_SYNTH_CHECKBOX::OnClick, this );
        InvalidateBestSize();
        SetMinSize( DoGetBestSize() );
    }

    bool GetValue() const { return m_checked; }
    void SetValue( bool checked ) { m_checked = checked; Refresh(); }
    void SetLabel( const wxString& label ) override { m_label = label; InvalidateBestSize(); SetMinSize( DoGetBestSize() ); Refresh(); }
    wxString GetLabel() const override { return m_label; }
    bool SetForegroundColour( const wxColour& col ) override { m_foreground = col; Refresh(); return true; }
    bool SetFont( const wxFont& font ) override { m_font = font; InvalidateBestSize(); SetMinSize( DoGetBestSize() ); Refresh(); return true; }
    wxSize DoGetBestSize() const override
    {
        wxClientDC dc( const_cast<DOC_SYNTH_CHECKBOX*>( this ) );
        dc.SetFont( m_font );
        wxSize textSize = dc.GetTextExtent( m_label );
        return wxSize( textSize.GetWidth() + 24, std::max( textSize.GetHeight(), 16 ) + 4 );
    }

private:
    void OnPaint( wxPaintEvent& evt )
    {
        wxPaintDC dc( this );
        dc.SetBackgroundMode( wxTRANSPARENT );
        dc.SetFont( m_font );

        // Draw checkbox box
        int boxSize = 14;
        int boxY = ( GetSize().GetHeight() - boxSize ) / 2;
        dc.SetPen( wxPen( m_foreground, 2 ) );
        dc.SetBrush( wxBrush( wxColour( 20, 10, 40 ) ) );
        dc.DrawRectangle( 2, boxY, boxSize, boxSize );

        // Draw checkmark if checked
        if( m_checked )
        {
            dc.SetPen( wxPen( m_foreground, 2 ) );
            dc.DrawLine( 4, boxY + boxSize/2, 6, boxY + boxSize - 3 );
            dc.DrawLine( 6, boxY + boxSize - 3, 14, boxY + 2 );
        }

        // Draw label
        dc.SetTextForeground( m_foreground );
        dc.DrawText( m_label, boxSize + 8, 2 );
    }
    void OnEraseBackground( wxEraseEvent& ) { /* Do nothing - key for transparency */ }
    void OnClick( wxMouseEvent& evt )
    {
        m_checked = !m_checked;
        Refresh();
        wxCommandEvent event( wxEVT_CHECKBOX, GetId() );
        event.SetInt( m_checked ? 1 : 0 );
        event.SetEventObject( this );
        ProcessWindowEvent( event );
    }

    wxString m_label;
    bool     m_checked;
    wxColour m_foreground;
    wxFont   m_font;
};

// Neon-styled button
class DOC_NEON_BUTTON : public wxPanel
{
public:
    DOC_NEON_BUTTON( wxWindow* parent, wxWindowID id, const wxString& label,
                     const wxColour& glowColor = DOC_MAGENTA )
        : wxPanel( parent, id ), m_label( label ), m_glowColor( glowColor ),
          m_hover( false ), m_glowIntensity( 0.5f ), m_enabled( true )
    {
        SetMinSize( wxSize( 120, 40 ) );
        SetBackgroundStyle( wxBG_STYLE_PAINT );
        Bind( wxEVT_PAINT, &DOC_NEON_BUTTON::OnPaint, this );
        Bind( wxEVT_ENTER_WINDOW, &DOC_NEON_BUTTON::OnMouseEnter, this );
        Bind( wxEVT_LEAVE_WINDOW, &DOC_NEON_BUTTON::OnMouseLeave, this );
        Bind( wxEVT_LEFT_DOWN, &DOC_NEON_BUTTON::OnClick, this );
    }

    void SetGlowIntensity( float intensity ) { m_glowIntensity = intensity; Refresh(); }
    void SetEnabled( bool enabled ) { m_enabled = enabled; Refresh(); }
    void SetLabel( const wxString& label ) override { m_label = label; Refresh(); }

private:
    void OnPaint( wxPaintEvent& evt )
    {
        wxPaintDC dc( this );
        wxSize size = GetSize();

        dc.SetBrush( wxBrush( wxColour( 20, 10, 40 ) ) );
        dc.SetPen( *wxTRANSPARENT_PEN );
        dc.DrawRectangle( 0, 0, size.GetWidth(), size.GetHeight() );

        int glowAlpha = m_enabled ? (int)(m_glowIntensity * (m_hover ? 255 : 180)) : 60;

        for( int i = 3; i >= 0; i-- )
        {
            int alpha = glowAlpha / (i + 1);
            dc.SetPen( wxPen( wxColour( m_glowColor.Red(), m_glowColor.Green(), m_glowColor.Blue(), alpha ), i + 1 ) );
            dc.SetBrush( *wxTRANSPARENT_BRUSH );
            dc.DrawRoundedRectangle( i, i, size.GetWidth() - 2*i, size.GetHeight() - 2*i, 5 );
        }

        dc.SetFont( wxFont( 11, wxFONTFAMILY_SWISS, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_BOLD ) );
        wxColour textColor = m_enabled ? m_glowColor : wxColour( 80, 80, 80 );
        dc.SetTextForeground( textColor );
        wxSize textSize = dc.GetTextExtent( m_label );
        dc.DrawText( m_label, (size.GetWidth() - textSize.GetWidth()) / 2,
                    (size.GetHeight() - textSize.GetHeight()) / 2 );
    }

    void OnMouseEnter( wxMouseEvent& evt ) { m_hover = true; Refresh(); }
    void OnMouseLeave( wxMouseEvent& evt ) { m_hover = false; Refresh(); }
    void OnClick( wxMouseEvent& evt )
    {
        if( m_enabled )
        {
            wxCommandEvent event( wxEVT_BUTTON, GetId() );
            event.SetEventObject( this );
            ProcessWindowEvent( event );
        }
    }

    wxString  m_label;
    wxColour  m_glowColor;
    bool      m_hover;
    float     m_glowIntensity;
    bool      m_enabled;
};

const wxString DIALOG_DOC_GENERATOR::DOC_TYPE_DESCRIPTION = wxT( "Circuit Description" );
const wxString DIALOG_DOC_GENERATOR::DOC_TYPE_BLOCK_DIAGRAM = wxT( "Block Diagram Description" );
const wxString DIALOG_DOC_GENERATOR::DOC_TYPE_PIN_TABLE = wxT( "Pin Assignment Table" );
const wxString DIALOG_DOC_GENERATOR::DOC_TYPE_DESIGN_NOTES = wxT( "Design Notes" );
const wxString DIALOG_DOC_GENERATOR::DOC_TYPE_README = wxT( "README.md" );
const wxString DIALOG_DOC_GENERATOR::DOC_TYPE_FULL_REPORT = wxT( "Full Technical Report" );


DIALOG_DOC_GENERATOR::DIALOG_DOC_GENERATOR( SCH_EDIT_FRAME* aParent ) :
        DIALOG_SHIM( aParent, wxID_ANY, wxT( "DOCUMENTATION GENERATOR" ), wxDefaultPosition,
                     wxSize( 850, 750 ), wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER ),
        m_parent( aParent ),
        m_animPhase( 0.0f )
{
    m_alive = std::make_shared<std::atomic<bool>>( true );
    m_requestToken = 0;
    m_queryInProgress = false;

    SetSizeHints( wxSize( 650, 550 ), wxDefaultSize );

    m_mainPanel = new DOC_SYNTHWAVE_PANEL( this );

    wxBoxSizer* dialogSizer = new wxBoxSizer( wxVERTICAL );
    dialogSizer->Add( m_mainPanel, 1, wxEXPAND );
    SetSizer( dialogSizer );

    wxBoxSizer* mainSizer = new wxBoxSizer( wxVERTICAL );

    // Title - using transparent label
    DOC_SYNTH_LABEL* titleLabel = new DOC_SYNTH_LABEL( m_mainPanel, wxID_ANY, wxT( "DOCUMENTATION GENERATOR" ) );
    wxFont titleFont = titleLabel->GetFont();
    titleFont.SetPointSize( 18 );
    titleFont.SetWeight( wxFONTWEIGHT_BOLD );
    titleLabel->SetFont( titleFont );
    titleLabel->SetForegroundColour( DOC_MAGENTA );
    mainSizer->Add( titleLabel, 0, wxALL | wxALIGN_CENTER_HORIZONTAL, 10 );

    DOC_SYNTH_LABEL* subtitle = new DOC_SYNTH_LABEL( m_mainPanel, wxID_ANY, wxT( "[ AI-POWERED TECHNICAL DOCUMENTATION ]" ) );
    subtitle->SetForegroundColour( DOC_CYAN );
    mainSizer->Add( subtitle, 0, wxBOTTOM | wxALIGN_CENTER_HORIZONTAL, 15 );

    // Shared provider + context panels
    m_aiProviderPanel = new PANEL_AI_PROVIDER( m_mainPanel, AI_COLORS::NEON_PURPLE );
    mainSizer->Add( m_aiProviderPanel, 0, wxALIGN_CENTER_HORIZONTAL | wxBOTTOM, 8 );

    m_aiContextPanel = new PANEL_AI_CONTEXT( m_mainPanel, AI_CONTEXT::SCOPE::CURRENT_SHEET );
    mainSizer->Add( m_aiContextPanel, 0, wxALIGN_CENTER_HORIZONTAL | wxBOTTOM, 10 );

    // Document type selection
    wxBoxSizer* typeSizer = new wxBoxSizer( wxHORIZONTAL );
    DOC_SYNTH_LABEL* typeLabel = new DOC_SYNTH_LABEL( m_mainPanel, wxID_ANY, wxT( "Document Type:" ) );
    typeLabel->SetForegroundColour( DOC_YELLOW );
    typeSizer->Add( typeLabel, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 10 );

    m_docTypeChoice = new wxChoice( m_mainPanel, wxID_ANY );
    m_docTypeChoice->SetBackgroundColour( wxColour( 30, 15, 50 ) );
    m_docTypeChoice->SetForegroundColour( DOC_CYAN );
    m_docTypeChoice->Append( DOC_TYPE_DESCRIPTION );
    m_docTypeChoice->Append( DOC_TYPE_BLOCK_DIAGRAM );
    m_docTypeChoice->Append( DOC_TYPE_PIN_TABLE );
    m_docTypeChoice->Append( DOC_TYPE_DESIGN_NOTES );
    m_docTypeChoice->Append( DOC_TYPE_README );
    m_docTypeChoice->Append( DOC_TYPE_FULL_REPORT );
    m_docTypeChoice->SetSelection( 0 );
    typeSizer->Add( m_docTypeChoice, 1, wxEXPAND, 0 );
    mainSizer->Add( typeSizer, 0, wxEXPAND | wxLEFT | wxRIGHT, 15 );

    // Export format selection
    wxBoxSizer* formatSizer = new wxBoxSizer( wxHORIZONTAL );
    DOC_SYNTH_LABEL* formatLabel = new DOC_SYNTH_LABEL( m_mainPanel, wxID_ANY, wxT( "Export Format:" ) );
    formatLabel->SetForegroundColour( DOC_YELLOW );
    formatSizer->Add( formatLabel, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 10 );

    m_exportFormatChoice = new wxChoice( m_mainPanel, wxID_ANY );
    m_exportFormatChoice->SetBackgroundColour( wxColour( 30, 15, 50 ) );
    m_exportFormatChoice->SetForegroundColour( DOC_CYAN );
    m_exportFormatChoice->Append( wxT( "Markdown (.md)" ) );
    m_exportFormatChoice->Append( wxT( "HTML Report (.html)" ) );
    m_exportFormatChoice->Append( wxT( "Plain Text (.txt)" ) );
    m_exportFormatChoice->SetSelection( 0 );
    formatSizer->Add( m_exportFormatChoice, 1, wxEXPAND, 0 );
    mainSizer->Add( formatSizer, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 15 );

    // Options checkboxes - using custom transparent checkboxes
    DOC_SYNTH_LABEL* optLabel = new DOC_SYNTH_LABEL( m_mainPanel, wxID_ANY, wxT( "> OPTIONS:" ) );
    optLabel->SetForegroundColour( DOC_YELLOW );
    mainSizer->Add( optLabel, 0, wxLEFT | wxTOP, 15 );

    wxBoxSizer* checkSizer = new wxBoxSizer( wxHORIZONTAL );
    m_includeImageCheck = new DOC_SYNTH_CHECKBOX( m_mainPanel, wxID_ANY, wxT( "Include schematic image analysis" ) );
    m_includeImageCheck->SetForegroundColour( DOC_CYAN );
    static_cast<DOC_SYNTH_CHECKBOX*>( m_includeImageCheck )->SetValue( true );
    checkSizer->Add( m_includeImageCheck, 0, wxRIGHT, 20 );

    m_includeBomCheck = new DOC_SYNTH_CHECKBOX( m_mainPanel, wxID_ANY, wxT( "Include component list" ) );
    m_includeBomCheck->SetForegroundColour( DOC_CYAN );
    static_cast<DOC_SYNTH_CHECKBOX*>( m_includeBomCheck )->SetValue( true );
    checkSizer->Add( m_includeBomCheck, 0, wxRIGHT, 20 );

    m_includeNetlistCheck = new DOC_SYNTH_CHECKBOX( m_mainPanel, wxID_ANY, wxT( "Include net info" ) );
    m_includeNetlistCheck->SetForegroundColour( DOC_CYAN );
    static_cast<DOC_SYNTH_CHECKBOX*>( m_includeNetlistCheck )->SetValue( true );
    checkSizer->Add( m_includeNetlistCheck, 0, 0 );
    mainSizer->Add( checkSizer, 0, wxLEFT | wxRIGHT | wxTOP, 15 );

    // Generate button
    m_generateBtn = new DOC_NEON_BUTTON( m_mainPanel, wxID_ANY, wxT( ">> GENERATE <<" ), DOC_MAGENTA );
    m_generateBtn->SetMinSize( wxSize( 200, 45 ) );
    mainSizer->Add( m_generateBtn, 0, wxALIGN_CENTER_HORIZONTAL | wxTOP | wxBOTTOM, 15 );

    // Progress
    m_progressGauge = new wxGauge( m_mainPanel, wxID_ANY, 100, wxDefaultPosition, wxSize( -1, 8 ) );
    mainSizer->Add( m_progressGauge, 0, wxEXPAND | wxLEFT | wxRIGHT, 15 );

    m_statusLabel = new DOC_SYNTH_LABEL( m_mainPanel, wxID_ANY, wxT( "Ready" ) );
    m_statusLabel->SetForegroundColour( wxColour( 0, 255, 180 ) );
    mainSizer->Add( m_statusLabel, 0, wxLEFT | wxTOP, 15 );
    // New improved UI components
    m_statusIndicator = new AI_STATUS_INDICATOR( m_mainPanel );
    m_statusIndicator->SetStatus( AI_STATUS_INDICATOR::READY );
    mainSizer->Add( m_statusIndicator, 0, wxALIGN_CENTER_HORIZONTAL | wxTOP, 8 );

    m_progressBarNew = new AI_PROGRESS_BAR( m_mainPanel, AI_COLORS::NEON_PURPLE );
    m_progressBarNew->SetProgress( 0 );
    mainSizer->Add( m_progressBarNew, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 15 );

    // Output text area
    DOC_SYNTH_LABEL* outputLabel = new DOC_SYNTH_LABEL( m_mainPanel, wxID_ANY, wxT( "> GENERATED OUTPUT:" ) );
    outputLabel->SetForegroundColour( DOC_YELLOW );
    mainSizer->Add( outputLabel, 0, wxLEFT | wxTOP, 15 );

    m_outputText = new wxTextCtrl( m_mainPanel, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize,
                                   wxTE_MULTILINE | wxTE_READONLY | wxHSCROLL | wxBORDER_SIMPLE );
    m_outputText->SetBackgroundColour( wxColour( 10, 3, 20 ) );
    m_outputText->SetForegroundColour( wxColour( 0, 255, 180 ) );
    wxFont monoFont( 10, wxFONTFAMILY_TELETYPE, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_NORMAL );
    m_outputText->SetFont( monoFont );
    mainSizer->Add( m_outputText, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 15 );

    // Bottom buttons
    wxBoxSizer* btnSizer = new wxBoxSizer( wxHORIZONTAL );

    m_copyBtn = new DOC_NEON_BUTTON( m_mainPanel, wxID_ANY, wxT( "COPY" ), DOC_CYAN );
    m_copyBtn->SetEnabled( false );
    btnSizer->Add( m_copyBtn, 0, wxRIGHT, 5 );

    m_exportBtn = new DOC_NEON_BUTTON( m_mainPanel, wxID_ANY, wxT( "EXPORT" ), DOC_GREEN );
    m_exportBtn->SetEnabled( false );
    btnSizer->Add( m_exportBtn, 0, wxRIGHT, 5 );

    btnSizer->AddStretchSpacer();

    m_closeBtn = new DOC_NEON_BUTTON( m_mainPanel, wxID_CLOSE, wxT( "CLOSE" ), DOC_PINK );
    btnSizer->Add( m_closeBtn, 0, 0, 0 );

    mainSizer->Add( btnSizer, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 15 );

    m_mainPanel->SetSizer( mainSizer );
    Layout();
    Centre( wxBOTH );

    // Animation timer
    m_animTimer = new wxTimer( this );
    Bind( wxEVT_TIMER, &DIALOG_DOC_GENERATOR::OnAnimTimer, this );
    m_animTimer->Start( 50 );

    // Bind events
    Bind( wxEVT_BUTTON, &DIALOG_DOC_GENERATOR::OnGenerateClick, this, m_generateBtn->GetId() );
    Bind( wxEVT_BUTTON, &DIALOG_DOC_GENERATOR::OnExportClick, this, m_exportBtn->GetId() );
    Bind( wxEVT_BUTTON, &DIALOG_DOC_GENERATOR::OnCopyClick, this, m_copyBtn->GetId() );
    Bind( wxEVT_BUTTON, &DIALOG_DOC_GENERATOR::OnClose, this, m_closeBtn->GetId() );
    m_docTypeChoice->Bind( wxEVT_CHOICE, &DIALOG_DOC_GENERATOR::OnDocTypeChanged, this );
}


DIALOG_DOC_GENERATOR::~DIALOG_DOC_GENERATOR()
{
    if( m_alive )
        m_alive->store( false );
    m_requestToken++;

    if( m_animTimer )
    {
        m_animTimer->Stop();
        delete m_animTimer;
    }
}


void DIALOG_DOC_GENERATOR::OnAnimTimer( wxTimerEvent& aEvent )
{
    m_animPhase += 0.05f;
    if( m_animPhase > 6.28318f )
        m_animPhase -= 6.28318f;

    DOC_SYNTHWAVE_PANEL* panel = dynamic_cast<DOC_SYNTHWAVE_PANEL*>( m_mainPanel );
    if( panel )
        panel->SetAnimationPhase( m_animPhase );

    float pulse = 0.5f + 0.3f * sin( m_animPhase * 2.0f );
    DOC_NEON_BUTTON* generateBtn = dynamic_cast<DOC_NEON_BUTTON*>( m_generateBtn );
    if( generateBtn )
        generateBtn->SetGlowIntensity( pulse );
    // Animate new improved components
    m_statusIndicator->SetAnimationPhase( m_animPhase );
    m_progressBarNew->SetAnimationPhase( m_animPhase );
}


void DIALOG_DOC_GENERATOR::OnDocTypeChanged( wxCommandEvent& aEvent )
{
    // Could update description based on type selected
}


void DIALOG_DOC_GENERATOR::OnGenerateClick( wxCommandEvent& aEvent )
{
    DOC_NEON_BUTTON* generateBtn = dynamic_cast<DOC_NEON_BUTTON*>( m_generateBtn );
    DOC_NEON_BUTTON* copyBtn = dynamic_cast<DOC_NEON_BUTTON*>( m_copyBtn );
    DOC_NEON_BUTTON* exportBtn = dynamic_cast<DOC_NEON_BUTTON*>( m_exportBtn );

    if( m_queryInProgress )
    {
        // Soft-cancel: we cannot abort the HTTP call, but we ignore its result.
        m_requestToken++;
        m_queryInProgress = false;

        if( generateBtn )
        {
            generateBtn->SetLabel( wxT( ">> GENERATE <<" ) );
            generateBtn->SetEnabled( true );
        }

        if( copyBtn ) copyBtn->SetEnabled( !m_lastGeneratedContent.IsEmpty() );
        if( exportBtn ) exportBtn->SetEnabled( !m_lastGeneratedContent.IsEmpty() );

        m_statusLabel->SetLabel( wxT( ">> CANCELED" ) );
        m_statusIndicator->SetStatus( AI_STATUS_INDICATOR::WARNING, wxT( "CANCELED" ) );
        m_progressBarNew->SetIndeterminate( false );
        m_progressBarNew->SetProgress( 0 );
        if( m_aiProviderPanel )
            m_aiProviderPanel->SetControlsEnabled( true );
        if( m_aiContextPanel )
            m_aiContextPanel->SetControlsEnabled( true );
        if( m_docTypeChoice )
            m_docTypeChoice->Enable( true );
        if( m_includeImageCheck )
            static_cast<DOC_SYNTH_CHECKBOX*>( m_includeImageCheck )->Enable( true );
        if( m_includeBomCheck )
            static_cast<DOC_SYNTH_CHECKBOX*>( m_includeBomCheck )->Enable( true );
        if( m_includeNetlistCheck )
            static_cast<DOC_SYNTH_CHECKBOX*>( m_includeNetlistCheck )->Enable( true );

        m_progressGauge->SetValue( 0 );
        return;
    }

    wxString docType = m_docTypeChoice->GetStringSelection();

    AI_PROVIDER_MANAGER& mgr = AI_PROVIDER_MANAGER::Instance();
    auto provider = mgr.GetCurrentProvider();

    if( !provider )
    {
        m_statusIndicator->SetStatus( AI_STATUS_INDICATOR::ERROR_STATUS, wxT( "NO PROVIDER" ) );
        m_outputText->SetValue( wxT( "Error: No AI provider configured.\n\nPlease configure an AI provider in Tools > AI Assistant." ) );
        return;
    }

    if( !provider->IsConfigured() )
    {
        m_statusIndicator->SetStatus( AI_STATUS_INDICATOR::ERROR_STATUS, wxT( "NOT CONFIGURED" ) );
        m_outputText->SetValue( wxString::Format(
                wxT( "Error: %s is not configured.\n\nPlease set your API key in Tools > AI Assistant > CONFIG." ),
                provider->GetName() ) );
        return;
    }

    // Build prompt (main thread)
    wxString prompt = AI_CONTEXT::EngineeringPreamble() + GetDocTypePrompt( docType );
    prompt += wxT( "\n\n" );

    bool includeBom = static_cast<DOC_SYNTH_CHECKBOX*>( m_includeBomCheck )->GetValue();
    bool includeNetlist = static_cast<DOC_SYNTH_CHECKBOX*>( m_includeNetlistCheck )->GetValue();
    bool includeImage = static_cast<DOC_SYNTH_CHECKBOX*>( m_includeImageCheck )->GetValue() && provider->SupportsVision();

    if( includeBom || includeNetlist )
    {
        prompt += wxT( "SCHEMATIC INFORMATION:\n" );
        prompt += GetSchematicContext();
        prompt += wxT( "\n\n" );
    }

    wxString imageBase64;
    if( includeImage )
        imageBase64 = CaptureSchematicImage();

    if( m_aiProviderPanel )
        m_aiProviderPanel->SetControlsEnabled( false );
    if( m_aiContextPanel )
        m_aiContextPanel->SetControlsEnabled( false );
    if( m_docTypeChoice )
        m_docTypeChoice->Enable( false );
    if( m_includeImageCheck )
        static_cast<DOC_SYNTH_CHECKBOX*>( m_includeImageCheck )->Enable( false );
    if( m_includeBomCheck )
        static_cast<DOC_SYNTH_CHECKBOX*>( m_includeBomCheck )->Enable( false );
    if( m_includeNetlistCheck )
        static_cast<DOC_SYNTH_CHECKBOX*>( m_includeNetlistCheck )->Enable( false );

    // UI state
    m_statusLabel->SetLabel( wxT( ">> GENERATING DOCUMENTATION..." ) );

    if( generateBtn )
    {
        generateBtn->SetLabel( wxT( "CANCEL" ) );
        generateBtn->SetEnabled( true );
    }

    if( copyBtn ) copyBtn->SetEnabled( false );
    if( exportBtn ) exportBtn->SetEnabled( false );

    m_progressGauge->Pulse();
    m_statusIndicator->SetStatus( AI_STATUS_INDICATOR::WORKING, wxT( "GENERATING" ) );
    m_progressBarNew->SetIndeterminate( true );
    m_queryInProgress = true;
    std::uint64_t token = ++m_requestToken;
    std::shared_ptr<std::atomic<bool>> alive = m_alive;
    wxYield();

    if( token != m_requestToken.load() )
        return;

    std::thread( [this, alive, token, provider, prompt, imageBase64]()
    {
        AI_RESPONSE response;
        if( !imageBase64.IsEmpty() && provider->SupportsVision() )
            response = provider->QueryWithImage( prompt, imageBase64, wxT( "image/png" ) );
        else
            response = provider->Query( prompt );

        wxString result = response.success ? response.text
                                          : wxString::Format( wxT( "Error generating documentation:\n\n%s" ),
                                                              response.error );

        wxTheApp->CallAfter( [this, alive, token, result]()
        {
            if( !alive || !alive->load() )
                return;

            if( token != m_requestToken.load() )
                return; // canceled/superseded

            m_queryInProgress = false;

            if( m_aiProviderPanel )
                m_aiProviderPanel->SetControlsEnabled( true );

            if( m_aiContextPanel )
                m_aiContextPanel->SetControlsEnabled( true );

            if( m_docTypeChoice )
                m_docTypeChoice->Enable( true );

            if( m_includeImageCheck )
                m_includeImageCheck->Enable( true );

            if( m_includeBomCheck )
                m_includeBomCheck->Enable( true );

            if( m_includeNetlistCheck )
                m_includeNetlistCheck->Enable( true );

            DOC_NEON_BUTTON* generateBtn2 = dynamic_cast<DOC_NEON_BUTTON*>( m_generateBtn );
            DOC_NEON_BUTTON* copyBtn2 = dynamic_cast<DOC_NEON_BUTTON*>( m_copyBtn );
            DOC_NEON_BUTTON* exportBtn2 = dynamic_cast<DOC_NEON_BUTTON*>( m_exportBtn );

            if( generateBtn2 )
            {
                generateBtn2->SetLabel( wxT( ">> GENERATE <<" ) );
                generateBtn2->SetEnabled( true );
            }

            m_outputText->SetValue( result );

            bool looksLikeError = result.IsEmpty() || result.StartsWith( wxT( "Error" ) );

            if( looksLikeError )
            {
                m_lastGeneratedContent.Clear();
                if( copyBtn2 ) copyBtn2->SetEnabled( false );
                if( exportBtn2 ) exportBtn2->SetEnabled( false );

                wxString out = result;
                if( out.IsEmpty() )
                    out = wxT( "Error: Empty response from provider." );

                m_outputText->SetValue( out );
                m_statusLabel->SetLabel( wxT( ">> GENERATION FAILED - CHECK AI PROVIDER" ) );
                m_statusIndicator->SetStatus( AI_STATUS_INDICATOR::ERROR_STATUS, wxT( "FAILED" ) );
                m_progressBarNew->SetIndeterminate( false );
                m_progressBarNew->SetProgress( 0 );
            }
            else
            {
                m_lastGeneratedContent = result;
                if( copyBtn2 ) copyBtn2->SetEnabled( true );
                if( exportBtn2 ) exportBtn2->SetEnabled( true );

                m_statusLabel->SetLabel( wxT( ">> DOCUMENTATION GENERATED SUCCESSFULLY" ) );
                m_statusIndicator->SetStatus( AI_STATUS_INDICATOR::SUCCESS, wxT( "COMPLETE" ) );
                m_progressBarNew->SetIndeterminate( false );
                m_progressBarNew->SetProgress( 100 );
            }

            m_progressGauge->SetValue( 100 );
        } );
    } ).detach();
}


void DIALOG_DOC_GENERATOR::OnExportClick( wxCommandEvent& aEvent )
{
    wxString content = m_outputText->GetValue();
    if( content.IsEmpty() )
        return;

    int formatSelection = m_exportFormatChoice->GetSelection();
    wxString defaultExt;
    wxString wildcard;

    switch( formatSelection )
    {
    case 0: // Markdown
        defaultExt = wxT( "md" );
        wildcard = wxT( "Markdown files (*.md)|*.md|All files (*.*)|*.*" );
        break;
    case 1: // HTML
        defaultExt = wxT( "html" );
        wildcard = wxT( "HTML files (*.html)|*.html|All files (*.*)|*.*" );
        break;
    case 2: // Plain Text
        defaultExt = wxT( "txt" );
        wildcard = wxT( "Text files (*.txt)|*.txt|All files (*.*)|*.*" );
        break;
    default:
        defaultExt = wxT( "md" );
        wildcard = wxT( "All files (*.*)|*.*" );
    }

    wxFileDialog saveDialog( this, wxT( "Export Documentation" ), wxEmptyString,
                             wxT( "documentation." ) + defaultExt, wildcard,
                             wxFD_SAVE | wxFD_OVERWRITE_PROMPT );

    if( saveDialog.ShowModal() == wxID_OK )
    {
        wxString path = saveDialog.GetPath();
        wxFileOutputStream output( path );

        if( output.IsOk() )
        {
            wxString exportContent;

            if( formatSelection == 1 ) // HTML
            {
                exportContent = GenerateHTMLReport( content );
            }
            else
            {
                exportContent = content;
            }

            output.Write( exportContent.utf8_str(), exportContent.Len() );
            output.Close();
            m_statusLabel->SetLabel( wxT( ">> EXPORTED: " ) + path );
        }
        else
        {
            wxMessageBox( wxT( "Failed to write file." ), wxT( "Export Error" ),
                         wxOK | wxICON_ERROR, this );
        }
    }
}


wxString DIALOG_DOC_GENERATOR::GenerateHTMLReport( const wxString& aMarkdownContent )
{
    wxString html;

    html += wxT( "<!DOCTYPE html>\n" );
    html += wxT( "<html lang=\"en\">\n" );
    html += wxT( "<head>\n" );
    html += wxT( "    <meta charset=\"UTF-8\">\n" );
    html += wxT( "    <meta name=\"viewport\" content=\"width=device-width, initial-scale=1.0\">\n" );
    html += wxT( "    <title>Schematic Documentation - KiCad AI</title>\n" );
    html += wxT( "    <style>\n" );
    html += wxT( "        :root {\n" );
    html += wxT( "            --bg-dark: #0f0520;\n" );
    html += wxT( "            --bg-mid: #1a0a30;\n" );
    html += wxT( "            --pink: #ff0080;\n" );
    html += wxT( "            --cyan: #00ffff;\n" );
    html += wxT( "            --purple: #8b00ff;\n" );
    html += wxT( "            --yellow: #ffff00;\n" );
    html += wxT( "            --green: #00ff64;\n" );
    html += wxT( "            --orange: #ff6600;\n" );
    html += wxT( "            --text: #e0e0e0;\n" );
    html += wxT( "        }\n" );
    html += wxT( "        * { margin: 0; padding: 0; box-sizing: border-box; }\n" );
    html += wxT( "        body {\n" );
    html += wxT( "            font-family: 'Segoe UI', Tahoma, Geneva, Verdana, sans-serif;\n" );
    html += wxT( "            background: linear-gradient(135deg, var(--bg-dark) 0%, var(--bg-mid) 100%);\n" );
    html += wxT( "            color: var(--text);\n" );
    html += wxT( "            min-height: 100vh;\n" );
    html += wxT( "            padding: 40px;\n" );
    html += wxT( "        }\n" );
    html += wxT( "        .container {\n" );
    html += wxT( "            max-width: 1100px;\n" );
    html += wxT( "            margin: 0 auto;\n" );
    html += wxT( "            background: rgba(26, 10, 48, 0.9);\n" );
    html += wxT( "            border-radius: 15px;\n" );
    html += wxT( "            padding: 40px;\n" );
    html += wxT( "            box-shadow: 0 0 30px rgba(139, 0, 255, 0.3), 0 0 60px rgba(255, 0, 128, 0.1);\n" );
    html += wxT( "            border: 1px solid var(--purple);\n" );
    html += wxT( "        }\n" );
    html += wxT( "        .header {\n" );
    html += wxT( "            text-align: center;\n" );
    html += wxT( "            margin-bottom: 40px;\n" );
    html += wxT( "            padding-bottom: 20px;\n" );
    html += wxT( "            border-bottom: 2px solid var(--pink);\n" );
    html += wxT( "        }\n" );
    html += wxT( "        .header h1 {\n" );
    html += wxT( "            font-size: 2.5em;\n" );
    html += wxT( "            color: var(--pink);\n" );
    html += wxT( "            text-shadow: 0 0 20px var(--pink), 0 0 40px var(--pink);\n" );
    html += wxT( "            margin-bottom: 10px;\n" );
    html += wxT( "        }\n" );
    html += wxT( "        .header .subtitle {\n" );
    html += wxT( "            color: var(--cyan);\n" );
    html += wxT( "            font-size: 1.1em;\n" );
    html += wxT( "        }\n" );
    // Table of Contents styles
    html += wxT( "        .toc {\n" );
    html += wxT( "            background: rgba(0, 0, 0, 0.3);\n" );
    html += wxT( "            border: 1px solid var(--purple);\n" );
    html += wxT( "            border-radius: 10px;\n" );
    html += wxT( "            padding: 20px;\n" );
    html += wxT( "            margin-bottom: 30px;\n" );
    html += wxT( "        }\n" );
    html += wxT( "        .toc h2 {\n" );
    html += wxT( "            color: var(--cyan);\n" );
    html += wxT( "            font-size: 1.2em;\n" );
    html += wxT( "            margin-bottom: 15px;\n" );
    html += wxT( "            text-shadow: 0 0 10px var(--cyan);\n" );
    html += wxT( "        }\n" );
    html += wxT( "        .toc ul { list-style: none; }\n" );
    html += wxT( "        .toc li { margin: 8px 0; }\n" );
    html += wxT( "        .toc a {\n" );
    html += wxT( "            color: var(--text);\n" );
    html += wxT( "            text-decoration: none;\n" );
    html += wxT( "            transition: color 0.3s, text-shadow 0.3s;\n" );
    html += wxT( "        }\n" );
    html += wxT( "        .toc a:hover {\n" );
    html += wxT( "            color: var(--pink);\n" );
    html += wxT( "            text-shadow: 0 0 8px var(--pink);\n" );
    html += wxT( "        }\n" );
    html += wxT( "        .toc .toc-h2 { margin-left: 0; }\n" );
    html += wxT( "        .toc .toc-h3 { margin-left: 20px; }\n" );
    html += wxT( "        .content {\n" );
    html += wxT( "            line-height: 1.8;\n" );
    html += wxT( "        }\n" );
    html += wxT( "        .content h1, .content h2, .content h3 {\n" );
    html += wxT( "            color: var(--cyan);\n" );
    html += wxT( "            margin-top: 30px;\n" );
    html += wxT( "            margin-bottom: 15px;\n" );
    html += wxT( "            text-shadow: 0 0 10px var(--cyan);\n" );
    html += wxT( "        }\n" );
    html += wxT( "        .content h1 { font-size: 1.8em; border-bottom: 1px solid var(--purple); padding-bottom: 10px; }\n" );
    html += wxT( "        .content h2 { font-size: 1.5em; color: var(--yellow); text-shadow: 0 0 10px var(--yellow); }\n" );
    html += wxT( "        .content h3 { font-size: 1.2em; color: var(--green); text-shadow: 0 0 8px var(--green); }\n" );
    html += wxT( "        .content p { margin-bottom: 15px; }\n" );
    html += wxT( "        .content ul, .content ol {\n" );
    html += wxT( "            margin-left: 25px;\n" );
    html += wxT( "            margin-bottom: 15px;\n" );
    html += wxT( "        }\n" );
    html += wxT( "        .content li { margin-bottom: 8px; }\n" );
    html += wxT( "        .content code {\n" );
    html += wxT( "            background: rgba(139, 0, 255, 0.2);\n" );
    html += wxT( "            padding: 2px 6px;\n" );
    html += wxT( "            border-radius: 4px;\n" );
    html += wxT( "            font-family: 'Consolas', monospace;\n" );
    html += wxT( "            color: var(--green);\n" );
    html += wxT( "        }\n" );
    html += wxT( "        .content pre {\n" );
    html += wxT( "            background: rgba(0, 0, 0, 0.5);\n" );
    html += wxT( "            padding: 20px;\n" );
    html += wxT( "            border-radius: 8px;\n" );
    html += wxT( "            overflow-x: auto;\n" );
    html += wxT( "            border-left: 3px solid var(--pink);\n" );
    html += wxT( "            margin-bottom: 20px;\n" );
    html += wxT( "        }\n" );
    html += wxT( "        .content table {\n" );
    html += wxT( "            width: 100%;\n" );
    html += wxT( "            border-collapse: collapse;\n" );
    html += wxT( "            margin: 20px 0;\n" );
    html += wxT( "        }\n" );
    html += wxT( "        .content th, .content td {\n" );
    html += wxT( "            padding: 12px;\n" );
    html += wxT( "            text-align: left;\n" );
    html += wxT( "            border: 1px solid var(--purple);\n" );
    html += wxT( "        }\n" );
    html += wxT( "        .content th {\n" );
    html += wxT( "            background: rgba(139, 0, 255, 0.3);\n" );
    html += wxT( "            color: var(--cyan);\n" );
    html += wxT( "        }\n" );
    html += wxT( "        .content tr:nth-child(even) { background: rgba(255, 255, 255, 0.03); }\n" );
    // Block Diagram CSS
    html += wxT( "        .block-diagram-container {\n" );
    html += wxT( "            background: rgba(0, 0, 0, 0.4);\n" );
    html += wxT( "            border: 2px solid var(--purple);\n" );
    html += wxT( "            border-radius: 15px;\n" );
    html += wxT( "            padding: 30px;\n" );
    html += wxT( "            margin: 30px 0;\n" );
    html += wxT( "            position: relative;\n" );
    html += wxT( "            min-height: 400px;\n" );
    html += wxT( "        }\n" );
    html += wxT( "        .block-diagram-title {\n" );
    html += wxT( "            text-align: center;\n" );
    html += wxT( "            color: var(--cyan);\n" );
    html += wxT( "            font-size: 1.4em;\n" );
    html += wxT( "            margin-bottom: 25px;\n" );
    html += wxT( "            text-shadow: 0 0 15px var(--cyan);\n" );
    html += wxT( "        }\n" );
    html += wxT( "        .block-diagram {\n" );
    html += wxT( "            display: flex;\n" );
    html += wxT( "            flex-wrap: wrap;\n" );
    html += wxT( "            justify-content: center;\n" );
    html += wxT( "            gap: 20px;\n" );
    html += wxT( "            position: relative;\n" );
    html += wxT( "        }\n" );
    html += wxT( "        .diagram-block {\n" );
    html += wxT( "            min-width: 160px;\n" );
    html += wxT( "            max-width: 220px;\n" );
    html += wxT( "            padding: 15px;\n" );
    html += wxT( "            border-radius: 10px;\n" );
    html += wxT( "            text-align: center;\n" );
    html += wxT( "            transition: all 0.3s ease;\n" );
    html += wxT( "            cursor: default;\n" );
    html += wxT( "        }\n" );
    html += wxT( "        .diagram-block:hover {\n" );
    html += wxT( "            transform: translateY(-5px);\n" );
    html += wxT( "        }\n" );
    html += wxT( "        .diagram-block.power {\n" );
    html += wxT( "            background: linear-gradient(135deg, rgba(255,0,128,0.2) 0%, rgba(255,0,128,0.1) 100%);\n" );
    html += wxT( "            border: 2px solid var(--pink);\n" );
    html += wxT( "            box-shadow: 0 0 15px rgba(255,0,128,0.4), inset 0 0 20px rgba(255,0,128,0.1);\n" );
    html += wxT( "        }\n" );
    html += wxT( "        .diagram-block.power:hover { box-shadow: 0 0 25px rgba(255,0,128,0.6), inset 0 0 30px rgba(255,0,128,0.2); }\n" );
    html += wxT( "        .diagram-block.power .block-label { color: var(--pink); }\n" );
    html += wxT( "        .diagram-block.processing, .diagram-block.digital {\n" );
    html += wxT( "            background: linear-gradient(135deg, rgba(0,255,255,0.2) 0%, rgba(0,255,255,0.1) 100%);\n" );
    html += wxT( "            border: 2px solid var(--cyan);\n" );
    html += wxT( "            box-shadow: 0 0 15px rgba(0,255,255,0.4), inset 0 0 20px rgba(0,255,255,0.1);\n" );
    html += wxT( "        }\n" );
    html += wxT( "        .diagram-block.processing:hover, .diagram-block.digital:hover { box-shadow: 0 0 25px rgba(0,255,255,0.6), inset 0 0 30px rgba(0,255,255,0.2); }\n" );
    html += wxT( "        .diagram-block.processing .block-label, .diagram-block.digital .block-label { color: var(--cyan); }\n" );
    html += wxT( "        .diagram-block.io, .diagram-block.communication {\n" );
    html += wxT( "            background: linear-gradient(135deg, rgba(139,0,255,0.2) 0%, rgba(139,0,255,0.1) 100%);\n" );
    html += wxT( "            border: 2px solid var(--purple);\n" );
    html += wxT( "            box-shadow: 0 0 15px rgba(139,0,255,0.4), inset 0 0 20px rgba(139,0,255,0.1);\n" );
    html += wxT( "        }\n" );
    html += wxT( "        .diagram-block.io:hover, .diagram-block.communication:hover { box-shadow: 0 0 25px rgba(139,0,255,0.6), inset 0 0 30px rgba(139,0,255,0.2); }\n" );
    html += wxT( "        .diagram-block.io .block-label, .diagram-block.communication .block-label { color: var(--purple); }\n" );
    html += wxT( "        .diagram-block.analog {\n" );
    html += wxT( "            background: linear-gradient(135deg, rgba(255,255,0,0.2) 0%, rgba(255,255,0,0.1) 100%);\n" );
    html += wxT( "            border: 2px solid var(--yellow);\n" );
    html += wxT( "            box-shadow: 0 0 15px rgba(255,255,0,0.4), inset 0 0 20px rgba(255,255,0,0.1);\n" );
    html += wxT( "        }\n" );
    html += wxT( "        .diagram-block.analog:hover { box-shadow: 0 0 25px rgba(255,255,0,0.6), inset 0 0 30px rgba(255,255,0,0.2); }\n" );
    html += wxT( "        .diagram-block.analog .block-label { color: var(--yellow); }\n" );
    html += wxT( "        .diagram-block.memory {\n" );
    html += wxT( "            background: linear-gradient(135deg, rgba(0,255,100,0.2) 0%, rgba(0,255,100,0.1) 100%);\n" );
    html += wxT( "            border: 2px solid var(--green);\n" );
    html += wxT( "            box-shadow: 0 0 15px rgba(0,255,100,0.4), inset 0 0 20px rgba(0,255,100,0.1);\n" );
    html += wxT( "        }\n" );
    html += wxT( "        .diagram-block.memory:hover { box-shadow: 0 0 25px rgba(0,255,100,0.6), inset 0 0 30px rgba(0,255,100,0.2); }\n" );
    html += wxT( "        .diagram-block.memory .block-label { color: var(--green); }\n" );
    html += wxT( "        .block-label {\n" );
    html += wxT( "            font-weight: bold;\n" );
    html += wxT( "            font-size: 1.1em;\n" );
    html += wxT( "            margin-bottom: 8px;\n" );
    html += wxT( "            text-shadow: 0 0 10px currentColor;\n" );
    html += wxT( "        }\n" );
    html += wxT( "        .block-desc {\n" );
    html += wxT( "            font-size: 0.85em;\n" );
    html += wxT( "            color: #aaa;\n" );
    html += wxT( "            margin-bottom: 8px;\n" );
    html += wxT( "        }\n" );
    html += wxT( "        .block-components {\n" );
    html += wxT( "            font-size: 0.75em;\n" );
    html += wxT( "            color: #888;\n" );
    html += wxT( "            font-family: 'Consolas', monospace;\n" );
    html += wxT( "        }\n" );
    html += wxT( "        .power-rails {\n" );
    html += wxT( "            display: flex;\n" );
    html += wxT( "            justify-content: center;\n" );
    html += wxT( "            gap: 15px;\n" );
    html += wxT( "            margin-top: 25px;\n" );
    html += wxT( "            flex-wrap: wrap;\n" );
    html += wxT( "        }\n" );
    html += wxT( "        .power-rail {\n" );
    html += wxT( "            padding: 8px 16px;\n" );
    html += wxT( "            border-radius: 20px;\n" );
    html += wxT( "            font-size: 0.9em;\n" );
    html += wxT( "            font-weight: bold;\n" );
    html += wxT( "        }\n" );
    html += wxT( "        .power-rail.vcc {\n" );
    html += wxT( "            background: rgba(255,0,128,0.2);\n" );
    html += wxT( "            border: 1px solid var(--pink);\n" );
    html += wxT( "            color: var(--pink);\n" );
    html += wxT( "        }\n" );
    html += wxT( "        .power-rail.gnd {\n" );
    html += wxT( "            background: rgba(100,100,100,0.3);\n" );
    html += wxT( "            border: 1px solid #666;\n" );
    html += wxT( "            color: #aaa;\n" );
    html += wxT( "        }\n" );
    html += wxT( "        .connections-list {\n" );
    html += wxT( "            margin-top: 25px;\n" );
    html += wxT( "            padding: 15px;\n" );
    html += wxT( "            background: rgba(0,0,0,0.3);\n" );
    html += wxT( "            border-radius: 8px;\n" );
    html += wxT( "        }\n" );
    html += wxT( "        .connections-list h4 {\n" );
    html += wxT( "            color: var(--cyan);\n" );
    html += wxT( "            margin-bottom: 10px;\n" );
    html += wxT( "        }\n" );
    html += wxT( "        .connection-item {\n" );
    html += wxT( "            display: flex;\n" );
    html += wxT( "            align-items: center;\n" );
    html += wxT( "            gap: 10px;\n" );
    html += wxT( "            padding: 5px 0;\n" );
    html += wxT( "            font-size: 0.9em;\n" );
    html += wxT( "        }\n" );
    html += wxT( "        .connection-arrow {\n" );
    html += wxT( "            color: var(--pink);\n" );
    html += wxT( "            font-weight: bold;\n" );
    html += wxT( "        }\n" );
    html += wxT( "        .connection-label {\n" );
    html += wxT( "            color: var(--yellow);\n" );
    html += wxT( "            font-style: italic;\n" );
    html += wxT( "        }\n" );
    // New CSS for hierarchical grid block diagram
    html += wxT( "        .diagram-wrapper {\n" );
    html += wxT( "            position: relative;\n" );
    html += wxT( "            min-height: 300px;\n" );
    html += wxT( "        }\n" );
    html += wxT( "        .connection-svg {\n" );
    html += wxT( "            position: absolute;\n" );
    html += wxT( "            top: 0;\n" );
    html += wxT( "            left: 0;\n" );
    html += wxT( "            pointer-events: none;\n" );
    html += wxT( "            z-index: 1;\n" );
    html += wxT( "        }\n" );
    html += wxT( "        .block-diagram-grid {\n" );
    html += wxT( "            position: relative;\n" );
    html += wxT( "            z-index: 2;\n" );
    html += wxT( "            padding: 20px;\n" );
    html += wxT( "        }\n" );
    html += wxT( "        .diagram-block.input {\n" );
    html += wxT( "            background: linear-gradient(135deg, rgba(0,200,255,0.2) 0%, rgba(0,200,255,0.1) 100%);\n" );
    html += wxT( "            border: 2px solid #00c8ff;\n" );
    html += wxT( "            box-shadow: 0 0 15px rgba(0,200,255,0.4), inset 0 0 20px rgba(0,200,255,0.1);\n" );
    html += wxT( "        }\n" );
    html += wxT( "        .diagram-block.input:hover { box-shadow: 0 0 25px rgba(0,200,255,0.6), inset 0 0 30px rgba(0,200,255,0.2); }\n" );
    html += wxT( "        .diagram-block.input .block-label { color: #00c8ff; }\n" );
    html += wxT( "        .diagram-block.output {\n" );
    html += wxT( "            background: linear-gradient(135deg, rgba(255,100,0,0.2) 0%, rgba(255,100,0,0.1) 100%);\n" );
    html += wxT( "            border: 2px solid #ff6400;\n" );
    html += wxT( "            box-shadow: 0 0 15px rgba(255,100,0,0.4), inset 0 0 20px rgba(255,100,0,0.1);\n" );
    html += wxT( "        }\n" );
    html += wxT( "        .diagram-block.output:hover { box-shadow: 0 0 25px rgba(255,100,0,0.6), inset 0 0 30px rgba(255,100,0,0.2); }\n" );
    html += wxT( "        .diagram-block.output .block-label { color: #ff6400; }\n" );
    html += wxT( "        .power-rails-label {\n" );
    html += wxT( "            color: var(--pink);\n" );
    html += wxT( "            font-weight: bold;\n" );
    html += wxT( "            margin-right: 10px;\n" );
    html += wxT( "        }\n" );
    html += wxT( "        .signal-flow-legend {\n" );
    html += wxT( "            display: flex;\n" );
    html += wxT( "            justify-content: center;\n" );
    html += wxT( "            gap: 20px;\n" );
    html += wxT( "            margin: 20px 0;\n" );
    html += wxT( "            flex-wrap: wrap;\n" );
    html += wxT( "            padding: 15px;\n" );
    html += wxT( "            background: rgba(0,0,0,0.3);\n" );
    html += wxT( "            border-radius: 8px;\n" );
    html += wxT( "        }\n" );
    html += wxT( "        .legend-title {\n" );
    html += wxT( "            color: #aaa;\n" );
    html += wxT( "            font-weight: bold;\n" );
    html += wxT( "        }\n" );
    html += wxT( "        .legend-item {\n" );
    html += wxT( "            display: flex;\n" );
    html += wxT( "            align-items: center;\n" );
    html += wxT( "            gap: 8px;\n" );
    html += wxT( "            font-size: 0.85em;\n" );
    html += wxT( "        }\n" );
    html += wxT( "        .legend-line {\n" );
    html += wxT( "            width: 30px;\n" );
    html += wxT( "            height: 3px;\n" );
    html += wxT( "            border-radius: 2px;\n" );
    html += wxT( "        }\n" );
    html += wxT( "        .legend-item.power .legend-line { background: #ff2d95; box-shadow: 0 0 8px #ff2d95; }\n" );
    html += wxT( "        .legend-item.power { color: #ff2d95; }\n" );
    html += wxT( "        .legend-item.signal .legend-line { background: #00f0ff; box-shadow: 0 0 8px #00f0ff; }\n" );
    html += wxT( "        .legend-item.signal { color: #00f0ff; }\n" );
    html += wxT( "        .legend-item.data .legend-line { background: #00ff9f; box-shadow: 0 0 8px #00ff9f; }\n" );
    html += wxT( "        .legend-item.data { color: #00ff9f; }\n" );
    html += wxT( "        .legend-item.control .legend-line { background: #f0f; box-shadow: 0 0 8px #f0f; }\n" );
    html += wxT( "        .legend-item.control { color: #f0f; }\n" );
    html += wxT( "        .connections-table {\n" );
    html += wxT( "            margin-top: 25px;\n" );
    html += wxT( "            background: rgba(0,0,0,0.3);\n" );
    html += wxT( "            border-radius: 8px;\n" );
    html += wxT( "            padding: 15px;\n" );
    html += wxT( "        }\n" );
    html += wxT( "        .connections-table h4 {\n" );
    html += wxT( "            color: var(--cyan);\n" );
    html += wxT( "            margin-bottom: 15px;\n" );
    html += wxT( "            text-shadow: 0 0 10px var(--cyan);\n" );
    html += wxT( "        }\n" );
    html += wxT( "        .connections-table table {\n" );
    html += wxT( "            width: 100%;\n" );
    html += wxT( "            border-collapse: collapse;\n" );
    html += wxT( "        }\n" );
    html += wxT( "        .connections-table th {\n" );
    html += wxT( "            background: rgba(139,0,255,0.2);\n" );
    html += wxT( "            color: var(--purple);\n" );
    html += wxT( "            padding: 10px;\n" );
    html += wxT( "            text-align: left;\n" );
    html += wxT( "            border-bottom: 2px solid var(--purple);\n" );
    html += wxT( "        }\n" );
    html += wxT( "        .connections-table td {\n" );
    html += wxT( "            padding: 8px 10px;\n" );
    html += wxT( "            border-bottom: 1px solid rgba(255,255,255,0.1);\n" );
    html += wxT( "        }\n" );
    html += wxT( "        .connections-table tr:hover {\n" );
    html += wxT( "            background: rgba(255,255,255,0.05);\n" );
    html += wxT( "        }\n" );
    html += wxT( "        .conn-type-badge {\n" );
    html += wxT( "            display: inline-block;\n" );
    html += wxT( "            padding: 3px 10px;\n" );
    html += wxT( "            border-radius: 12px;\n" );
    html += wxT( "            font-size: 0.75em;\n" );
    html += wxT( "            text-transform: uppercase;\n" );
    html += wxT( "        }\n" );
    html += wxT( "        .conn-type-badge.power { background: rgba(255,45,149,0.3); color: #ff2d95; border: 1px solid #ff2d95; }\n" );
    html += wxT( "        .conn-type-badge.signal { background: rgba(0,240,255,0.3); color: #00f0ff; border: 1px solid #00f0ff; }\n" );
    html += wxT( "        .conn-type-badge.data { background: rgba(0,255,159,0.3); color: #00ff9f; border: 1px solid #00ff9f; }\n" );
    html += wxT( "        .conn-type-badge.control { background: rgba(255,0,255,0.3); color: #f0f; border: 1px solid #f0f; }\n" );
    html += wxT( "        .conn-type-badge.analog { background: rgba(255,221,0,0.3); color: #ffdd00; border: 1px solid #ffdd00; }\n" );
    html += wxT( "        .connection-path {\n" );
    html += wxT( "            transition: stroke-width 0.2s, filter 0.2s;\n" );
    html += wxT( "        }\n" );
    html += wxT( "        .connection-path:hover {\n" );
    html += wxT( "            stroke-width: 4;\n" );
    html += wxT( "            filter: drop-shadow(0 0 5px currentColor);\n" );
    html += wxT( "        }\n" );
    html += wxT( "        .footer {\n" );
    html += wxT( "            margin-top: 40px;\n" );
    html += wxT( "            padding-top: 20px;\n" );
    html += wxT( "            border-top: 1px solid var(--purple);\n" );
    html += wxT( "            text-align: center;\n" );
    html += wxT( "            color: #888;\n" );
    html += wxT( "            font-size: 0.9em;\n" );
    html += wxT( "        }\n" );
    html += wxT( "        .neon-badge {\n" );
    html += wxT( "            display: inline-block;\n" );
    html += wxT( "            padding: 5px 15px;\n" );
    html += wxT( "            background: transparent;\n" );
    html += wxT( "            border: 2px solid var(--cyan);\n" );
    html += wxT( "            border-radius: 20px;\n" );
    html += wxT( "            color: var(--cyan);\n" );
    html += wxT( "            font-size: 0.8em;\n" );
    html += wxT( "            box-shadow: 0 0 10px var(--cyan);\n" );
    html += wxT( "        }\n" );
    html += wxT( "        @media print {\n" );
    html += wxT( "            body { background: white; color: black; padding: 20px; }\n" );
    html += wxT( "            .container { box-shadow: none; border: 1px solid #ccc; }\n" );
    html += wxT( "            .header h1 { color: #333; text-shadow: none; }\n" );
    html += wxT( "            .content h1, .content h2, .content h3 { color: #333; text-shadow: none; }\n" );
    html += wxT( "            .diagram-block { box-shadow: none; }\n" );
    html += wxT( "        }\n" );
    html += wxT( "    </style>\n" );
    html += wxT( "</head>\n" );
    html += wxT( "<body>\n" );
    html += wxT( "    <div class=\"container\">\n" );
    html += wxT( "        <div class=\"header\">\n" );
    html += wxT( "            <h1>SCHEMATIC DOCUMENTATION</h1>\n" );
    html += wxT( "            <div class=\"subtitle\">Generated by KiCad AI Documentation Generator</div>\n" );
    html += wxT( "        </div>\n" );

    // Convert markdown to HTML and extract headings for TOC
    wxString converted = ConvertMarkdownToHTML( aMarkdownContent );

    // Generate Table of Contents from headings
    html += wxT( "        <nav class=\"toc\">\n" );
    html += wxT( "            <h2>TABLE OF CONTENTS</h2>\n" );
    html += wxT( "            <ul id=\"toc-list\"></ul>\n" );
    html += wxT( "        </nav>\n" );

    html += wxT( "        <div class=\"content\">\n" );
    html += converted;
    html += wxT( "        </div>\n" );

    html += wxT( "        <div class=\"footer\">\n" );
    html += wxT( "            <span class=\"neon-badge\">AI GENERATED</span>\n" );
    html += wxT( "            <p style=\"margin-top: 15px;\">Generated using KiCad AI Documentation Generator</p>\n" );
    html += wxT( "        </div>\n" );
    html += wxT( "    </div>\n" );

    // JavaScript for TOC generation and block diagram rendering
    html += wxT( "    <script>\n" );
    html += wxT( "    document.addEventListener('DOMContentLoaded', function() {\n" );
    html += wxT( "        // Generate Table of Contents\n" );
    html += wxT( "        const tocList = document.getElementById('toc-list');\n" );
    html += wxT( "        const headings = document.querySelectorAll('.content h1, .content h2, .content h3');\n" );
    html += wxT( "        let tocHtml = '';\n" );
    html += wxT( "        headings.forEach((h, i) => {\n" );
    html += wxT( "            const id = 'section-' + i;\n" );
    html += wxT( "            h.id = id;\n" );
    html += wxT( "            const level = h.tagName.toLowerCase();\n" );
    html += wxT( "            tocHtml += '<li class=\"toc-' + level + '\"><a href=\"#' + id + '\">' + h.textContent + '</a></li>';\n" );
    html += wxT( "        });\n" );
    html += wxT( "        if(tocList) tocList.innerHTML = tocHtml;\n" );
    html += wxT( "        if(headings.length === 0 && tocList) tocList.parentElement.style.display = 'none';\n" );
    html += wxT( "    });\n" );
    html += wxT( "    </script>\n" );

    html += wxT( "</body>\n" );
    html += wxT( "</html>\n" );

    return html;
}


wxString DIALOG_DOC_GENERATOR::RenderBlockDiagramFromJSON( const wxString& aJsonStr )
{
    wxString html;

    try
    {
        nlohmann::json jsonData = nlohmann::json::parse( aJsonStr.ToStdString() );

        // Determine grid size
        int gridRows = 5;
        int gridCols = 4;
        if( jsonData.contains( "gridSize" ) )
        {
            if( jsonData["gridSize"].contains( "rows" ) )
                gridRows = jsonData["gridSize"]["rows"].get<int>();
            if( jsonData["gridSize"].contains( "cols" ) )
                gridCols = jsonData["gridSize"]["cols"].get<int>();
        }

        html += wxT( "<div class=\"block-diagram-container\">\n" );

        // Title
        if( jsonData.contains( "title" ) && !jsonData["title"].is_null() )
        {
            html += wxT( "<div class=\"block-diagram-title\">" );
            html += wxString::FromUTF8( jsonData["title"].get_ref<const std::string&>() );
            html += wxT( "</div>\n" );
        }

        // SVG overlay for connection arrows
        html += wxT( "<div class=\"diagram-wrapper\">\n" );
        html += wxT( "<svg class=\"connection-svg\" id=\"connectionSvg\"></svg>\n" );

        // CSS Grid for blocks
        html += wxString::Format( wxT( "<div class=\"block-diagram-grid\" style=\"display: grid; grid-template-rows: repeat(%d, auto); grid-template-columns: repeat(%d, 1fr); gap: 20px; position: relative;\">\n" ), gridRows, gridCols );

        // Build block ID to position map for connection drawing
        wxString blockDataJson = wxT( "var blockPositions = {\n" );

        if( jsonData.contains( "blocks" ) && jsonData["blocks"].is_array() )
        {
            for( const auto& block : jsonData["blocks"] )
            {
                wxString blockId;
                wxString blockType = wxT( "processing" );
                int row = 0, col = 0;

                if( block.contains( "id" ) && !block["id"].is_null() )
                    blockId = wxString::FromUTF8( block["id"].get_ref<const std::string&>() );
                if( block.contains( "type" ) && !block["type"].is_null() )
                    blockType = wxString::FromUTF8( block["type"].get_ref<const std::string&>() );
                if( block.contains( "row" ) )
                    row = block["row"].get<int>();
                if( block.contains( "col" ) )
                    col = block["col"].get<int>();

                // CSS grid positions are 1-indexed
                int gridRow = row + 1;
                int gridCol = col + 1;

                html += wxString::Format( wxT( "<div class=\"diagram-block %s\" id=\"block_%s\" style=\"grid-row: %d; grid-column: %d;\">\n" ),
                                         blockType, blockId, gridRow, gridCol );

                // Add to position data
                if( !blockId.IsEmpty() )
                {
                    blockDataJson += wxString::Format( wxT( "  '%s': {row: %d, col: %d},\n" ), blockId, row, col );
                }

                if( block.contains( "label" ) && !block["label"].is_null() )
                {
                    html += wxT( "<div class=\"block-label\">" );
                    html += wxString::FromUTF8( block["label"].get_ref<const std::string&>() );
                    html += wxT( "</div>\n" );
                }

                if( block.contains( "description" ) && !block["description"].is_null() )
                {
                    html += wxT( "<div class=\"block-desc\">" );
                    html += wxString::FromUTF8( block["description"].get_ref<const std::string&>() );
                    html += wxT( "</div>\n" );
                }

                if( block.contains( "components" ) && block["components"].is_array() )
                {
                    html += wxT( "<div class=\"block-components\">" );
                    bool first = true;
                    for( const auto& comp : block["components"] )
                    {
                        if( !first ) html += wxT( ", " );
                        html += wxString::FromUTF8( comp.get_ref<const std::string&>() );
                        first = false;
                    }
                    html += wxT( "</div>\n" );
                }

                html += wxT( "</div>\n" );
            }
        }

        html += wxT( "</div>\n" );  // End grid
        html += wxT( "</div>\n" );  // End wrapper

        blockDataJson += wxT( "};\n" );

        // Power Rails
        if( jsonData.contains( "powerRails" ) && jsonData["powerRails"].is_array() && !jsonData["powerRails"].empty() )
        {
            html += wxT( "<div class=\"power-rails\">\n" );
            html += wxT( "<span class=\"power-rails-label\">Power Rails:</span>\n" );
            for( const auto& rail : jsonData["powerRails"] )
            {
                wxString railStr = wxString::FromUTF8( rail.get_ref<const std::string&>() );
                wxString railClass = railStr.Lower().Contains( wxT( "gnd" ) ) ? wxT( "gnd" ) : wxT( "vcc" );
                html += wxT( "<span class=\"power-rail " ) + railClass + wxT( "\">" );
                html += railStr;
                html += wxT( "</span>\n" );
            }
            html += wxT( "</div>\n" );
        }

        // Signal Flow Legend
        html += wxT( "<div class=\"signal-flow-legend\">\n" );
        html += wxT( "<span class=\"legend-title\">Signal Flow:</span>\n" );
        html += wxT( "<span class=\"legend-item power\"><span class=\"legend-line\"></span>Power</span>\n" );
        html += wxT( "<span class=\"legend-item signal\"><span class=\"legend-line\"></span>Signal</span>\n" );
        html += wxT( "<span class=\"legend-item data\"><span class=\"legend-line\"></span>Data</span>\n" );
        html += wxT( "<span class=\"legend-item control\"><span class=\"legend-line\"></span>Control</span>\n" );
        html += wxT( "</div>\n" );

        // Connections table
        if( jsonData.contains( "connections" ) && jsonData["connections"].is_array() && !jsonData["connections"].empty() )
        {
            html += wxT( "<div class=\"connections-table\">\n" );
            html += wxT( "<h4>Signal Connections</h4>\n" );
            html += wxT( "<table>\n" );
            html += wxT( "<thead><tr><th>From</th><th>Signal</th><th>To</th><th>Type</th></tr></thead>\n" );
            html += wxT( "<tbody>\n" );

            // Build connections JSON for SVG drawing
            wxString connectionsJson = wxT( "var connections = [\n" );

            for( const auto& conn : jsonData["connections"] )
            {
                wxString fromBlock, toBlock, connLabel, connType;

                if( conn.contains( "from" ) && !conn["from"].is_null() )
                    fromBlock = wxString::FromUTF8( conn["from"].get_ref<const std::string&>() );
                if( conn.contains( "to" ) && !conn["to"].is_null() )
                    toBlock = wxString::FromUTF8( conn["to"].get_ref<const std::string&>() );
                if( conn.contains( "label" ) && !conn["label"].is_null() )
                    connLabel = wxString::FromUTF8( conn["label"].get_ref<const std::string&>() );
                if( conn.contains( "type" ) && !conn["type"].is_null() )
                    connType = wxString::FromUTF8( conn["type"].get_ref<const std::string&>() );

                html += wxT( "<tr class=\"conn-" ) + connType + wxT( "\">" );
                html += wxT( "<td>" ) + fromBlock + wxT( "</td>" );
                html += wxT( "<td>" ) + connLabel + wxT( "</td>" );
                html += wxT( "<td>" ) + toBlock + wxT( "</td>" );
                html += wxT( "<td><span class=\"conn-type-badge " ) + connType + wxT( "\">" ) + connType + wxT( "</span></td>" );
                html += wxT( "</tr>\n" );

                connectionsJson += wxString::Format( wxT( "  {from: '%s', to: '%s', label: '%s', type: '%s'},\n" ),
                                                    fromBlock, toBlock, connLabel, connType );
            }

            html += wxT( "</tbody></table>\n" );
            html += wxT( "</div>\n" );

            connectionsJson += wxT( "];\n" );

            // JavaScript to draw SVG arrows
            html += wxT( "<script>\n" );
            html += blockDataJson;
            html += connectionsJson;
            html += wxT( "function drawConnections() {\n" );
            html += wxT( "  var svg = document.getElementById('connectionSvg');\n" );
            html += wxT( "  if(!svg) return;\n" );
            html += wxT( "  var wrapper = svg.parentElement;\n" );
            html += wxT( "  svg.style.width = wrapper.offsetWidth + 'px';\n" );
            html += wxT( "  svg.style.height = wrapper.offsetHeight + 'px';\n" );
            html += wxT( "  svg.innerHTML = '<defs><marker id=\"arrowhead-power\" markerWidth=\"10\" markerHeight=\"7\" refX=\"9\" refY=\"3.5\" orient=\"auto\"><polygon points=\"0 0, 10 3.5, 0 7\" fill=\"#ff2d95\"/></marker>" );
            html += wxT( "<marker id=\"arrowhead-signal\" markerWidth=\"10\" markerHeight=\"7\" refX=\"9\" refY=\"3.5\" orient=\"auto\"><polygon points=\"0 0, 10 3.5, 0 7\" fill=\"#00f0ff\"/></marker>" );
            html += wxT( "<marker id=\"arrowhead-data\" markerWidth=\"10\" markerHeight=\"7\" refX=\"9\" refY=\"3.5\" orient=\"auto\"><polygon points=\"0 0, 10 3.5, 0 7\" fill=\"#00ff9f\"/></marker>" );
            html += wxT( "<marker id=\"arrowhead-control\" markerWidth=\"10\" markerHeight=\"7\" refX=\"9\" refY=\"3.5\" orient=\"auto\"><polygon points=\"0 0, 10 3.5, 0 7\" fill=\"#f0f\"/></marker></defs>';\n" );
            html += wxT( "  connections.forEach(function(c) {\n" );
            html += wxT( "    var fromEl = document.getElementById('block_' + c.from);\n" );
            html += wxT( "    var toEl = document.getElementById('block_' + c.to);\n" );
            html += wxT( "    if(!fromEl || !toEl) return;\n" );
            html += wxT( "    var fromRect = fromEl.getBoundingClientRect();\n" );
            html += wxT( "    var toRect = toEl.getBoundingClientRect();\n" );
            html += wxT( "    var wrapperRect = wrapper.getBoundingClientRect();\n" );
            html += wxT( "    var x1 = fromRect.left + fromRect.width/2 - wrapperRect.left;\n" );
            html += wxT( "    var y1 = fromRect.bottom - wrapperRect.top;\n" );
            html += wxT( "    var x2 = toRect.left + toRect.width/2 - wrapperRect.left;\n" );
            html += wxT( "    var y2 = toRect.top - wrapperRect.top;\n" );
            html += wxT( "    var colors = {power: '#ff2d95', signal: '#00f0ff', data: '#00ff9f', control: '#f0f', analog: '#ffdd00'};\n" );
            html += wxT( "    var color = colors[c.type] || '#00f0ff';\n" );
            html += wxT( "    var marker = 'arrowhead-' + (c.type || 'signal');\n" );
            html += wxT( "    var path = document.createElementNS('http://www.w3.org/2000/svg', 'path');\n" );
            html += wxT( "    var midY = (y1 + y2) / 2;\n" );
            html += wxT( "    path.setAttribute('d', 'M ' + x1 + ' ' + y1 + ' C ' + x1 + ' ' + midY + ', ' + x2 + ' ' + midY + ', ' + x2 + ' ' + y2);\n" );
            html += wxT( "    path.setAttribute('stroke', color);\n" );
            html += wxT( "    path.setAttribute('stroke-width', '2');\n" );
            html += wxT( "    path.setAttribute('fill', 'none');\n" );
            html += wxT( "    path.setAttribute('marker-end', 'url(#' + marker + ')');\n" );
            html += wxT( "    path.setAttribute('class', 'connection-path');\n" );
            html += wxT( "    svg.appendChild(path);\n" );
            html += wxT( "  });\n" );
            html += wxT( "}\n" );
            html += wxT( "window.addEventListener('load', drawConnections);\n" );
            html += wxT( "window.addEventListener('resize', drawConnections);\n" );
            html += wxT( "</script>\n" );
        }

        html += wxT( "</div>\n" );  // End container
    }
    catch( const std::exception& )
    {
        // If JSON parsing fails, return empty - the raw text will be shown instead
        return wxEmptyString;
    }

    return html;
}


wxString DIALOG_DOC_GENERATOR::ConvertMarkdownToHTML( const wxString& aMarkdown )
{
    wxString html;
    wxString markdown = aMarkdown;

    // First, try to extract and render JSON block diagram
    // Look for ```json ... ``` blocks
    size_t jsonStart = markdown.find( wxT( "```json" ) );
    if( jsonStart != wxString::npos )
    {
        size_t jsonContentStart = jsonStart + 7;  // After "```json"
        size_t jsonEnd = markdown.find( wxT( "```" ), jsonContentStart );

        if( jsonEnd != wxString::npos )
        {
            wxString jsonStr = markdown.Mid( jsonContentStart, jsonEnd - jsonContentStart ).Trim( true ).Trim( false );
            wxString diagramHtml = RenderBlockDiagramFromJSON( jsonStr );

            if( !diagramHtml.IsEmpty() )
            {
                // Remove the JSON block from markdown and insert diagram HTML
                wxString beforeJson = markdown.Left( jsonStart );
                wxString afterJson = markdown.Mid( jsonEnd + 3 );

                // Process the parts separately
                html += ProcessMarkdownText( beforeJson );
                html += diagramHtml;
                html += ProcessMarkdownText( afterJson );
                return html;
            }
        }
    }

    // No JSON block found or parsing failed, process as regular markdown
    return ProcessMarkdownText( markdown );
}


wxString DIALOG_DOC_GENERATOR::ProcessMarkdownText( const wxString& aMarkdown )
{
    wxString html;
    wxStringTokenizer tokenizer( aMarkdown, wxT( "\n" ), wxTOKEN_RET_EMPTY );
    bool inCodeBlock = false;
    bool inList = false;
    bool inOrderedList = false;
    wxString codeBlockLang;

    while( tokenizer.HasMoreTokens() )
    {
        wxString line = tokenizer.GetNextToken();

        // Code blocks (skip JSON blocks as they're handled separately)
        if( line.StartsWith( wxT( "```" ) ) )
        {
            if( inCodeBlock )
            {
                html += wxT( "</code></pre>\n" );
                inCodeBlock = false;
                codeBlockLang.Clear();
            }
            else
            {
                codeBlockLang = line.Mid( 3 ).Trim();
                // Skip JSON code blocks entirely (already processed)
                if( codeBlockLang.Lower() == wxT( "json" ) )
                {
                    // Skip until end of JSON block
                    while( tokenizer.HasMoreTokens() )
                    {
                        wxString skipLine = tokenizer.GetNextToken();
                        if( skipLine.StartsWith( wxT( "```" ) ) )
                            break;
                    }
                    continue;
                }
                html += wxT( "<pre><code>" );
                inCodeBlock = true;
            }
            continue;
        }

        if( inCodeBlock )
        {
            // Escape HTML in code blocks
            wxString escaped = line;
            escaped.Replace( wxT( "&" ), wxT( "&amp;" ) );
            escaped.Replace( wxT( "<" ), wxT( "&lt;" ) );
            escaped.Replace( wxT( ">" ), wxT( "&gt;" ) );
            html += escaped + wxT( "\n" );
            continue;
        }

        // Close lists if we hit a non-list item
        if( inList && !line.StartsWith( wxT( "- " ) ) && !line.StartsWith( wxT( "* " ) ) && !line.Trim().IsEmpty() )
        {
            html += wxT( "</ul>\n" );
            inList = false;
        }
        if( inOrderedList && line.length() > 0 && !( wxIsdigit( line[0] ) && line.Contains( wxT( ". " ) ) ) && !line.Trim().IsEmpty() )
        {
            html += wxT( "</ol>\n" );
            inOrderedList = false;
        }

        // Skip lines that look like section markers (=== SECTION 1: ... ===)
        if( line.StartsWith( wxT( "===" ) ) && line.EndsWith( wxT( "===" ) ) )
            continue;

        // Headers
        if( line.StartsWith( wxT( "#### " ) ) )
        {
            html += wxT( "<h4>" ) + ProcessInlineMarkdown( line.Mid( 5 ) ) + wxT( "</h4>\n" );
            continue;
        }
        if( line.StartsWith( wxT( "### " ) ) )
        {
            html += wxT( "<h3>" ) + ProcessInlineMarkdown( line.Mid( 4 ) ) + wxT( "</h3>\n" );
            continue;
        }
        if( line.StartsWith( wxT( "## " ) ) )
        {
            html += wxT( "<h2>" ) + ProcessInlineMarkdown( line.Mid( 3 ) ) + wxT( "</h2>\n" );
            continue;
        }
        if( line.StartsWith( wxT( "# " ) ) )
        {
            html += wxT( "<h1>" ) + ProcessInlineMarkdown( line.Mid( 2 ) ) + wxT( "</h1>\n" );
            continue;
        }

        // Unordered list items
        if( line.StartsWith( wxT( "- " ) ) || line.StartsWith( wxT( "* " ) ) )
        {
            if( !inList )
            {
                html += wxT( "<ul>\n" );
                inList = true;
            }
            html += wxT( "<li>" ) + ProcessInlineMarkdown( line.Mid( 2 ) ) + wxT( "</li>\n" );
            continue;
        }

        // Ordered list items
        if( line.length() > 2 && wxIsdigit( line[0] ) )
        {
            size_t dotPos = line.find( wxT( ". " ) );
            if( dotPos != wxString::npos && dotPos < 4 )
            {
                if( !inOrderedList )
                {
                    html += wxT( "<ol>\n" );
                    inOrderedList = true;
                }
                html += wxT( "<li>" ) + ProcessInlineMarkdown( line.Mid( dotPos + 2 ) ) + wxT( "</li>\n" );
                continue;
            }
        }

        // Horizontal rule
        if( line.Trim() == wxT( "---" ) || line.Trim() == wxT( "***" ) || line.Trim() == wxT( "___" ) )
        {
            html += wxT( "<hr>\n" );
            continue;
        }

        // Empty line
        if( line.Trim().IsEmpty() )
        {
            continue;  // Skip empty lines, let CSS handle spacing
        }

        // Regular paragraph
        html += wxT( "<p>" ) + ProcessInlineMarkdown( line ) + wxT( "</p>\n" );
    }

    // Close any open lists
    if( inList )
        html += wxT( "</ul>\n" );
    if( inOrderedList )
        html += wxT( "</ol>\n" );
    if( inCodeBlock )
        html += wxT( "</code></pre>\n" );

    return html;
}


wxString DIALOG_DOC_GENERATOR::ProcessInlineMarkdown( const wxString& aText )
{
    wxString result = aText;

    // Bold **text** or __text__
    size_t pos = 0;
    while( ( pos = result.find( wxT( "**" ), pos ) ) != wxString::npos )
    {
        size_t end = result.find( wxT( "**" ), pos + 2 );
        if( end != wxString::npos )
        {
            wxString before = result.Left( pos );
            wxString bold = result.Mid( pos + 2, end - pos - 2 );
            wxString after = result.Mid( end + 2 );
            result = before + wxT( "<strong>" ) + bold + wxT( "</strong>" ) + after;
            pos = before.length() + 8 + bold.length() + 9;  // Move past the replacement
        }
        else
            break;
    }

    // Italic *text* or _text_ (but not **text**)
    pos = 0;
    while( ( pos = result.find( wxT( "*" ), pos ) ) != wxString::npos )
    {
        // Skip if it's part of ** (bold)
        if( pos + 1 < result.length() && result[pos + 1] == '*' )
        {
            pos += 2;
            continue;
        }
        if( pos > 0 && result[pos - 1] == '*' )
        {
            pos++;
            continue;
        }

        size_t end = result.find( wxT( "*" ), pos + 1 );
        if( end != wxString::npos && end > pos + 1 )
        {
            // Make sure it's not **
            if( end + 1 < result.length() && result[end + 1] == '*' )
            {
                pos = end + 2;
                continue;
            }

            wxString before = result.Left( pos );
            wxString italic = result.Mid( pos + 1, end - pos - 1 );
            wxString after = result.Mid( end + 1 );
            result = before + wxT( "<em>" ) + italic + wxT( "</em>" ) + after;
            pos = before.length() + 4 + italic.length() + 5;
        }
        else
            pos++;
    }

    // Inline code `text`
    pos = 0;
    while( ( pos = result.find( wxT( "`" ), pos ) ) != wxString::npos )
    {
        size_t end = result.find( wxT( "`" ), pos + 1 );
        if( end != wxString::npos )
        {
            wxString before = result.Left( pos );
            wxString code = result.Mid( pos + 1, end - pos - 1 );
            wxString after = result.Mid( end + 1 );
            // Escape HTML in inline code
            code.Replace( wxT( "&" ), wxT( "&amp;" ) );
            code.Replace( wxT( "<" ), wxT( "&lt;" ) );
            code.Replace( wxT( ">" ), wxT( "&gt;" ) );
            result = before + wxT( "<code>" ) + code + wxT( "</code>" ) + after;
            pos = before.length() + 6 + code.length() + 7;
        }
        else
            break;
    }

    return result;
}


void DIALOG_DOC_GENERATOR::OnCopyClick( wxCommandEvent& aEvent )
{
    wxString content = m_outputText->GetValue();
    if( content.IsEmpty() )
        return;

    if( wxTheClipboard->Open() )
    {
        wxTheClipboard->SetData( new wxTextDataObject( content ) );
        wxTheClipboard->Close();
        m_statusLabel->SetLabel( wxT( ">> COPIED TO CLIPBOARD" ) );
    }
}


void DIALOG_DOC_GENERATOR::OnClose( wxCommandEvent& aEvent )
{
    EndModal( wxID_CLOSE );
}


wxString DIALOG_DOC_GENERATOR::GetSchematicContext()
{
    wxString context;

    if( !m_parent )
        return context;

    bool includeComponents = static_cast<DOC_SYNTH_CHECKBOX*>( m_includeBomCheck )->GetValue();
    bool includeNets = static_cast<DOC_SYNTH_CHECKBOX*>( m_includeNetlistCheck )->GetValue();

    if( !includeComponents && !includeNets )
        return context;

    AI_CONTEXT::SCOPE scope = m_aiContextPanel ? m_aiContextPanel->GetScope()
                                              : AI_CONTEXT::SCOPE::CURRENT_SHEET;

    struct SYM_ENTRY
    {
        SCH_SYMBOL*    symbol;
        SCH_SHEET_PATH sheet;
    };

    std::vector<SYM_ENTRY> symbols;

    auto addSymbol = [&]( SCH_SYMBOL* symbol, const SCH_SHEET_PATH& sheet )
    {
        if( symbol )
            symbols.push_back( { symbol, sheet } );
    };

    if( scope == AI_CONTEXT::SCOPE::SELECTION )
    {
        SCH_SHEET_PATH sheet = m_parent->GetCurrentSheet();
        SELECTION& selection = m_parent->GetCurrentSelection();
        for( EDA_ITEM* item : selection )
        {
            if( SCH_SYMBOL* symbol = dynamic_cast<SCH_SYMBOL*>( item ) )
                addSymbol( symbol, sheet );
        }
    }
    else if( scope == AI_CONTEXT::SCOPE::CURRENT_SHEET )
    {
        SCH_SCREEN* screen = m_parent->GetScreen();
        if( !screen )
            return context;

        SCH_SHEET_PATH sheet = m_parent->GetCurrentSheet();
        for( SCH_ITEM* item : screen->Items().OfType( SCH_SYMBOL_T ) )
            addSymbol( static_cast<SCH_SYMBOL*>( item ), sheet );
    }
    else
    {
        SCHEMATIC& schematic = m_parent->Schematic();
        SCH_SHEET_LIST sheetList = schematic.Hierarchy();

        for( SCH_SHEET_PATH& sheet : sheetList )
        {
            SCH_SCREEN* sheetScreen = sheet.LastScreen();
            if( !sheetScreen )
                continue;

            for( SCH_ITEM* item : sheetScreen->Items().OfType( SCH_SYMBOL_T ) )
                addSymbol( static_cast<SCH_SYMBOL*>( item ), sheet );
        }
    }

    if( includeComponents )
    {
        context = wxT( "SCHEMATIC COMPONENTS:\n" );
        context += wxT( "====================\n\n" );

        // Group by reference prefix
        std::map<wxString, std::vector<size_t>> groupedSymbols;
        for( size_t i = 0; i < symbols.size(); i++ )
        {
            const SYM_ENTRY& entry = symbols[i];
            wxString ref = entry.symbol->GetRef( &entry.sheet );
            wxString prefix;
            for( size_t j = 0; j < ref.length(); j++ )
            {
                if( wxIsalpha( ref[j] ) )
                    prefix += ref[j];
                else
                    break;
            }
            groupedSymbols[prefix].push_back( i );
        }

        // Output grouped components
        for( const auto& [prefix, indices] : groupedSymbols )
        {
            wxString groupName;
            if( prefix == wxT( "R" ) ) groupName = wxT( "Resistors" );
            else if( prefix == wxT( "C" ) ) groupName = wxT( "Capacitors" );
            else if( prefix == wxT( "L" ) ) groupName = wxT( "Inductors" );
            else if( prefix == wxT( "D" ) ) groupName = wxT( "Diodes" );
            else if( prefix == wxT( "Q" ) ) groupName = wxT( "Transistors" );
            else if( prefix == wxT( "U" ) ) groupName = wxT( "ICs/Chips" );
            else if( prefix == wxT( "J" ) ) groupName = wxT( "Connectors" );
            else if( prefix == wxT( "SW" ) ) groupName = wxT( "Switches" );
            else if( prefix == wxT( "F" ) ) groupName = wxT( "Fuses" );
            else if( prefix == wxT( "LED" ) ) groupName = wxT( "LEDs" );
            else groupName = prefix + wxT( " Components" );

            context += wxString::Format( wxT( "%s (%zu):\n" ), groupName, indices.size() );

            for( size_t idx : indices )
            {
                const SYM_ENTRY& entry = symbols[idx];

                wxString ref = entry.symbol->GetRef( &entry.sheet );
                wxString value = entry.symbol->GetValue( true, &entry.sheet, false );
                wxString footprint = entry.symbol->GetFootprintFieldText( true, &entry.sheet, false );

                context += wxString::Format( wxT( "  - %s: %s" ), ref, value );
                if( !footprint.IsEmpty() )
                    context += wxString::Format( wxT( " [%s]" ), footprint );
                context += wxT( "\n" );
            }
            context += wxT( "\n" );
        }
    }

    // Add net information if requested
    if( includeNets )
    {
        context += wxT( "\nNET CONNECTIONS:\n" );
        context += wxT( "================\n\n" );

        std::set<wxString> nets;

        auto addLabelNet = [&]( SCH_ITEM* item )
        {
            if( !item )
                return;

            if( item->Type() == SCH_LABEL_T || item->Type() == SCH_GLOBAL_LABEL_T )
                nets.insert( static_cast<SCH_LABEL_BASE*>( item )->GetText() );
        };

        if( scope == AI_CONTEXT::SCOPE::SELECTION )
        {
            SELECTION& selection = m_parent->GetCurrentSelection();
            for( EDA_ITEM* item : selection )
            {
                if( SCH_ITEM* schItem = dynamic_cast<SCH_ITEM*>( item ) )
                    addLabelNet( schItem );
            }
        }
        else if( scope == AI_CONTEXT::SCOPE::CURRENT_SHEET )
        {
            SCH_SCREEN* screen = m_parent->GetScreen();
            if( screen )
            {
                for( SCH_ITEM* item : screen->Items() )
                    addLabelNet( item );
            }
        }
        else
        {
            SCHEMATIC& schematic = m_parent->Schematic();
            SCH_SHEET_LIST sheetList = schematic.Hierarchy();

            for( SCH_SHEET_PATH& sheet : sheetList )
            {
                SCH_SCREEN* sheetScreen = sheet.LastScreen();
                if( !sheetScreen )
                    continue;

                for( SCH_ITEM* item : sheetScreen->Items() )
                    addLabelNet( item );
            }
        }

        for( const wxString& net : nets )
            context += wxString::Format( wxT( "  - %s\n" ), net );

        // Power rails
        context += wxT( "\nPOWER RAILS:\n" );
        std::set<wxString> powerRails;
        for( const SYM_ENTRY& entry : symbols )
        {
            wxString libNickname = wxString( entry.symbol->GetLibId().GetLibNickname() );
            if( libNickname.Contains( wxT( "power" ) ) )
                powerRails.insert( entry.symbol->GetValue( true, &entry.sheet, false ) );
        }
        for( const wxString& rail : powerRails )
            context += wxString::Format( wxT( "  - %s\n" ), rail );
    }

    return context;
}


wxString DIALOG_DOC_GENERATOR::CaptureSchematicImage()
{
    SCH_SCREEN* screen = m_parent->GetScreen();
    if( !screen )
        return wxEmptyString;

    wxRect drawArea;
    VECTOR2I pageSize = m_parent->GetPageSizeIU();
    drawArea.SetSize( wxSize( pageSize.x, pageSize.y ) );

    double ppi = 150;
    double inch2Iu = 1000.0 * schIUScale.IU_PER_MILS;
    double scale = ppi / inch2Iu;
    wxSize dcsize = drawArea.GetSize();

    int maxdim = std::max( dcsize.x, dcsize.y );
    const int maxbitmapsize = 2000;
    while( int( maxdim * scale ) > maxbitmapsize )
    {
        ppi = ppi / 1.5;
        scale = ppi / inch2Iu;
    }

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

    // KiCad 10 removed SCH_EDIT_FRAME::PrintPage; single-page rendering now lives on
    // SCH_PRINTOUT. This mirrors SCH_EDIT_FRAME::DrawCurrentSheetToClipboard in
    // eeschema/sheet.cpp - the printout applies its own scaling, so reset the DC scale
    // first, and aForPrinting is false because we are drawing into a wxMemoryDC.
    dc.SetUserScale( 1.0, 1.0 );
    SCH_PRINTOUT printout( m_parent, wxEmptyString );
    printout.PrintPage( m_parent->GetScreen(), &dc, false );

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


wxString DIALOG_DOC_GENERATOR::GetDocTypePrompt( const wxString& aDocType )
{
    if( aDocType == DOC_TYPE_DESCRIPTION )
    {
        return wxT( "Generate a comprehensive technical description of this electronic circuit. "
                    "Include:\n"
                    "1. Overall purpose and function of the circuit\n"
                    "2. Main functional blocks and their roles\n"
                    "3. Key specifications and operating parameters\n"
                    "4. Signal flow description\n"
                    "5. Any notable design features or considerations\n\n"
                    "Format the output as clean, professional technical documentation." );
    }
    else if( aDocType == DOC_TYPE_BLOCK_DIAGRAM )
    {
        return wxT( "Create a HIGH-LEVEL SYSTEM ABSTRACTION block diagram for this schematic.\n\n"
                    "**ABSTRACTION PHILOSOPHY**:\n"
                    "- Think like a systems engineer, NOT a circuit tracer\n"
                    "- Show FUNCTIONAL SUBSYSTEMS, not individual connections\n"
                    "- Focus on WHAT each block does, not HOW it's wired\n"
                    "- Omit trivial/implicit connections (GND, power return paths)\n\n"
                    "**CRITICAL RULES FOR CONNECTIONS**:\n"
                    "1. **EXCLUDE GND** - Ground connections are implicit and universal. NEVER show GND as a connection.\n"
                    "2. **EXCLUDE trivial power** - Don't show VCC going to every chip. Only show power DISTRIBUTION from regulators.\n"
                    "3. **ABSTRACT signal buses** - Instead of showing SPI_CLK, SPI_MOSI, SPI_MISO separately, show 'SPI Bus'\n"
                    "4. **Group related signals** - I2C_SDA + I2C_SCL = 'I2C Bus', UART_TX + UART_RX = 'UART'\n"
                    "5. **Show functional intent** - Label connections by PURPOSE (e.g., 'Sensor Data', 'Control Signal', 'Audio Out')\n\n"
                    "**BLOCK LAYOUT (Rows 0-4)**:\n"
                    "- Row 0: POWER SUPPLY (regulators, power management)\n"
                    "- Row 1: INPUTS (sensors, connectors, interfaces)\n"
                    "- Row 2: PROCESSING (MCU, FPGA, logic)\n"
                    "- Row 3: OUTPUTS (drivers, amplifiers)\n"
                    "- Row 4: EXTERNAL (connectors, actuators)\n\n"
                    "**RESPONSE FORMAT**:\n\n"
                    "=== SECTION 1: JSON BLOCK DIAGRAM ===\n"
                    "```json\n"
                    "{\n"
                    "  \"title\": \"System Name\",\n"
                    "  \"gridSize\": {\"rows\": 5, \"cols\": 4},\n"
                    "  \"blocks\": [\n"
                    "    {\n"
                    "      \"id\": \"block_id\",\n"
                    "      \"label\": \"Functional Name\",\n"
                    "      \"description\": \"What this subsystem does\",\n"
                    "      \"type\": \"power|processing|io|analog|digital|communication|input|output\",\n"
                    "      \"row\": 0, \"col\": 1,\n"
                    "      \"components\": [\"U1: IC_Name\", \"Associated parts\"]\n"
                    "    }\n"
                    "  ],\n"
                    "  \"connections\": [\n"
                    "    {\n"
                    "      \"from\": \"source_id\",\n"
                    "      \"to\": \"dest_id\",\n"
                    "      \"label\": \"Abstracted Signal (e.g., 'SPI Bus', 'Audio Out', '3.3V Rail')\",\n"
                    "      \"type\": \"power|data|control|analog\",\n"
                    "      \"direction\": \"down|right|left|bidirectional\"\n"
                    "    }\n"
                    "  ],\n"
                    "  \"powerRails\": [\"+5V\", \"+3.3V\", \"+1.8V\"]\n"
                    "}\n"
                    "```\n\n"
                    "**CONNECTION ABSTRACTION EXAMPLES**:\n"
                    "- BAD: Show 10 individual GPIO connections -> GOOD: Show 'GPIO Port A' or 'Control Signals'\n"
                    "- BAD: Show VCC to every IC -> GOOD: Show '3.3V Rail' from regulator to 'Digital Subsystem'\n"
                    "- BAD: Show GND connections -> GOOD: Omit entirely (implicit)\n"
                    "- BAD: MOSI, MISO, SCK, CS as 4 lines -> GOOD: 'SPI Interface'\n\n"
                    "=== SECTION 2: SYSTEM DESCRIPTION ===\n"
                    "Provide a high-level description:\n"
                    "1. **System Overview** - What does this circuit DO (purpose, application)\n"
                    "2. **Architecture** - Major functional blocks and their relationships\n"
                    "3. **Data Flow** - How information moves through the system\n"
                    "4. **Power Architecture** - Power rails and distribution (without listing every chip)\n"
                    "5. **Key Interfaces** - External connections and protocols used\n\n"
                    "Focus on UNDERSTANDING, not enumeration." );
    }
    else if( aDocType == DOC_TYPE_PIN_TABLE )
    {
        return wxT( "Generate pin assignment tables for the main ICs and connectors in this schematic. "
                    "Include:\n"
                    "1. For each IC: pin number, pin name, connected net, function\n"
                    "2. For each connector: pin number, signal name, direction, description\n"
                    "3. Power pins and their voltage levels\n\n"
                    "Format as Markdown tables." );
    }
    else if( aDocType == DOC_TYPE_DESIGN_NOTES )
    {
        return wxT( "Generate design notes and considerations for this schematic. "
                    "Include:\n"
                    "1. Component selection rationale\n"
                    "2. Design trade-offs and decisions\n"
                    "3. Manufacturing considerations\n"
                    "4. Testing and debugging recommendations\n"
                    "5. Potential improvements or alternatives\n"
                    "6. Known limitations or constraints\n\n"
                    "Format as practical engineering notes." );
    }
    else if( aDocType == DOC_TYPE_README )
    {
        return wxT( "Generate a README.md file for this hardware project. "
                    "Include standard sections:\n"
                    "# Project Name (infer from circuit function)\n"
                    "## Overview\n"
                    "## Features\n"
                    "## Specifications\n"
                    "## Bill of Materials Summary\n"
                    "## Getting Started\n"
                    "## Usage\n"
                    "## License (placeholder)\n\n"
                    "Format as proper GitHub-flavored Markdown." );
    }
    else if( aDocType == DOC_TYPE_FULL_REPORT )
    {
        return wxT( "Generate a complete technical report for this schematic design. "
                    "Include all of the following sections:\n"
                    "1. Executive Summary\n"
                    "2. Circuit Description and Purpose\n"
                    "3. Functional Block Diagram (text description)\n"
                    "4. Component Analysis\n"
                    "5. Power Supply Architecture\n"
                    "6. Signal Flow Analysis\n"
                    "7. Design Considerations\n"
                    "8. Bill of Materials Summary\n"
                    "9. Testing Recommendations\n"
                    "10. Conclusions and Recommendations\n\n"
                    "Format as a professional engineering report in Markdown." );
    }

    return wxT( "Describe this electronic circuit schematic." );
}


wxString DIALOG_DOC_GENERATOR::GenerateDocumentation( const wxString& aDocType )
{
    AI_PROVIDER_MANAGER& mgr = AI_PROVIDER_MANAGER::Instance();
    auto provider = mgr.GetCurrentProvider();

    if( !provider )
    {
        return wxT( "Error: No AI provider configured.\n\nPlease configure an AI provider in Tools > AI Assistant first." );
    }

    if( !provider->IsConfigured() )
    {
        return wxString::Format( wxT( "Error: %s is not configured.\n\nPlease set your API key in Tools > AI Assistant > CONFIG." ),
                                provider->GetName() );
    }

    // Build the prompt
    wxString prompt = AI_CONTEXT::EngineeringPreamble() + GetDocTypePrompt( aDocType );
    prompt += wxT( "\n\n" );

    // Add schematic context
    if( static_cast<DOC_SYNTH_CHECKBOX*>( m_includeBomCheck )->GetValue() ||
        static_cast<DOC_SYNTH_CHECKBOX*>( m_includeNetlistCheck )->GetValue() )
    {
        prompt += wxT( "SCHEMATIC INFORMATION:\n" );
        prompt += GetSchematicContext();
        prompt += wxT( "\n" );
    }

    // Query AI with or without image
    AI_RESPONSE response;

    if( static_cast<DOC_SYNTH_CHECKBOX*>( m_includeImageCheck )->GetValue() && provider->SupportsVision() )
    {
        wxString imageBase64 = CaptureSchematicImage();
        response = provider->QueryWithImage( prompt, imageBase64, wxT( "image/png" ) );
    }
    else
    {
        response = provider->Query( prompt );
    }

    if( response.success )
    {
        return response.text;
    }
    else
    {
        return wxString::Format( wxT( "Error generating documentation:\n\n%s" ), response.error );
    }
}
