/*
 * Shared AI Provider Selection Panel implementation
 */

#include <dialogs/panel_ai_provider.h>
#include <wx/msgdlg.h>
#include <wx/textdlg.h>
#include <wx/clntdata.h>
#include <wx/dialog.h>
#include <wx/spinctrl.h>




namespace
{
class AI_PROVIDER_SETTINGS_DIALOG : public wxDialog
{
public:
    AI_PROVIDER_SETTINGS_DIALOG( wxWindow* aParent,
                                const wxString& aProviderName,
                                AI_PROVIDER_TYPE aProviderType,
                                const AI_PROVIDER_CONFIG& aInitialConfig,
                                const wxColour& aGlowColor ) :
            wxDialog( aParent, wxID_ANY,
                      wxString::Format( wxT( "%s Settings" ), aProviderName ),
                      wxDefaultPosition, wxDefaultSize,
                      wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER ),
            m_providerType( aProviderType ),
            m_config( aInitialConfig ),
            m_apiKeyCtrl( nullptr ),
            m_endpointCtrl( nullptr ),
            m_timeoutCtrl( nullptr ),
            m_maxTokensCtrl( nullptr ),
            m_tempCtrl( nullptr )
    {
        AI_GLOW_PANEL* panel = new AI_GLOW_PANEL( this, false, false );
        panel->SetGlowColor( aGlowColor );

        wxBoxSizer* dialogSizer = new wxBoxSizer( wxVERTICAL );
        dialogSizer->Add( panel, 1, wxEXPAND );
        SetSizer( dialogSizer );

        wxBoxSizer* mainSizer = new wxBoxSizer( wxVERTICAL );
        panel->SetSizer( mainSizer );

        AI_TRANSPARENT_LABEL* title = new AI_TRANSPARENT_LABEL(
                panel, wxID_ANY,
                wxString::Format( wxT( "%s SETTINGS" ), aProviderName.Upper() ) );
        title->SetForegroundColour( aGlowColor );
        wxFont titleFont = title->GetFont();
        titleFont.SetPointSize( 14 );
        titleFont.SetWeight( wxFONTWEIGHT_BOLD );
        title->SetFont( titleFont );
        mainSizer->Add( title, 0, wxTOP | wxBOTTOM | wxALIGN_CENTER_HORIZONTAL, AI_SPACING::MD );

        auto styleCtrl = [&]( wxWindow* w )
        {
            if( !w )
                return;
            w->SetBackgroundColour( wxColour( 20, 8, 40 ) );
            w->SetForegroundColour( AI_COLORS::NEON_CYAN );
        };

        auto makeLabel = [&]( const wxString& text )
        {
            AI_TRANSPARENT_LABEL* lbl = new AI_TRANSPARENT_LABEL( panel, wxID_ANY, text );
            lbl->SetForegroundColour( AI_COLORS::NEON_YELLOW );
            return lbl;
        };

        wxFlexGridSizer* grid = new wxFlexGridSizer( 2, AI_SPACING::SM, AI_SPACING::MD );
        grid->AddGrowableCol( 1, 1 );
        mainSizer->Add( grid, 0, wxEXPAND | wxLEFT | wxRIGHT, AI_SPACING::LG );

        if( m_providerType != AI_PROVIDER_TYPE::OLLAMA )
        {
            grid->Add( makeLabel( wxT( "API Key:" ) ), 0, wxALIGN_CENTER_VERTICAL );
            m_apiKeyCtrl = AI_UI::CreateStyledTextCtrl( panel, wxTE_PASSWORD );
            m_apiKeyCtrl->SetValue( m_config.apiKey );
            grid->Add( m_apiKeyCtrl, 1, wxEXPAND );
        }

        grid->Add( makeLabel( wxT( "Endpoint:" ) ), 0, wxALIGN_CENTER_VERTICAL );
        m_endpointCtrl = AI_UI::CreateStyledTextCtrl( panel );
        m_endpointCtrl->SetValue( m_config.apiEndpoint );
        grid->Add( m_endpointCtrl, 1, wxEXPAND );

        grid->Add( makeLabel( wxT( "Timeout (sec):" ) ), 0, wxALIGN_CENTER_VERTICAL );
        m_timeoutCtrl = new wxSpinCtrl( panel, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize,
                                        wxSP_ARROW_KEYS, 5, 3600, m_config.timeoutSeconds );
        styleCtrl( m_timeoutCtrl );
        grid->Add( m_timeoutCtrl, 0, wxEXPAND );

        grid->Add( makeLabel( wxT( "Max Tokens:" ) ), 0, wxALIGN_CENTER_VERTICAL );
        m_maxTokensCtrl = new wxSpinCtrl( panel, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize,
                                          wxSP_ARROW_KEYS, 1, 200000, m_config.maxTokens );
        styleCtrl( m_maxTokensCtrl );
        grid->Add( m_maxTokensCtrl, 0, wxEXPAND );

        grid->Add( makeLabel( wxT( "Temperature:" ) ), 0, wxALIGN_CENTER_VERTICAL );
        m_tempCtrl = new wxSpinCtrlDouble( panel, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize,
                                           wxSP_ARROW_KEYS, 0.0, 2.0,
                                           static_cast<double>( m_config.temperature ), 0.05 );
        m_tempCtrl->SetDigits( 2 );
        styleCtrl( m_tempCtrl );
        grid->Add( m_tempCtrl, 0, wxEXPAND );

        mainSizer->AddSpacer( AI_SPACING::MD );

        AI_TRANSPARENT_LABEL* note = new AI_TRANSPARENT_LABEL(
                panel, wxID_ANY,
                ( m_providerType == AI_PROVIDER_TYPE::OLLAMA )
                        ? wxT( "Endpoint is stored locally in your KiCad config." )
                        : wxT( "API keys are stored locally in your KiCad config." ) );
        note->SetForegroundColour( AI_COLORS::TEXT_SECONDARY );
        mainSizer->Add( note, 0, wxLEFT | wxRIGHT, AI_SPACING::LG );

        mainSizer->AddSpacer( AI_SPACING::MD );

        wxBoxSizer* btnSizer = new wxBoxSizer( wxHORIZONTAL );
        AI_NEON_BUTTON* cancelBtn = new AI_NEON_BUTTON( panel, wxID_CANCEL, wxT( "CANCEL" ), AI_COLORS::NEON_PINK );
        AI_NEON_BUTTON* saveBtn = new AI_NEON_BUTTON( panel, wxID_OK, wxT( "SAVE" ), aGlowColor );
        btnSizer->AddStretchSpacer();
        btnSizer->Add( cancelBtn, 0, wxRIGHT, AI_SPACING::SM );
        btnSizer->Add( saveBtn, 0 );
        mainSizer->Add( btnSizer, 0, wxEXPAND | wxALL, AI_SPACING::LG );

        Bind( wxEVT_BUTTON, &AI_PROVIDER_SETTINGS_DIALOG::OnCancel, this, wxID_CANCEL );
        Bind( wxEVT_BUTTON, &AI_PROVIDER_SETTINGS_DIALOG::OnSave, this, wxID_OK );

        Fit();
        SetMinSize( wxSize( 520, -1 ) );
        Centre( wxBOTH );
    }

    const AI_PROVIDER_CONFIG& GetConfig() const { return m_config; }

private:
    void OnCancel( wxCommandEvent& )
    {
        EndModal( wxID_CANCEL );
    }

    void OnSave( wxCommandEvent& )
    {
        if( m_apiKeyCtrl )
            m_config.apiKey = m_apiKeyCtrl->GetValue();

        if( m_endpointCtrl )
        {
            wxString endpoint = m_endpointCtrl->GetValue();
            endpoint.Trim( true ).Trim( false );

            if( endpoint.IsEmpty() )
            {
                wxMessageBox( wxT( "Endpoint cannot be empty." ), wxT( "Settings" ),
                              wxOK | wxICON_WARNING, this );
                return;
            }

            m_config.apiEndpoint = endpoint;
        }

        if( m_timeoutCtrl )
            m_config.timeoutSeconds = m_timeoutCtrl->GetValue();

        if( m_maxTokensCtrl )
            m_config.maxTokens = m_maxTokensCtrl->GetValue();

        if( m_tempCtrl )
            m_config.temperature = static_cast<float>( m_tempCtrl->GetValue() );

        EndModal( wxID_OK );
    }

private:
    AI_PROVIDER_TYPE    m_providerType;
    AI_PROVIDER_CONFIG  m_config;
    wxTextCtrl*         m_apiKeyCtrl;
    wxTextCtrl*         m_endpointCtrl;
    wxSpinCtrl*         m_timeoutCtrl;
    wxSpinCtrl*         m_maxTokensCtrl;
    wxSpinCtrlDouble*   m_tempCtrl;
};
}

PANEL_AI_PROVIDER::PANEL_AI_PROVIDER( wxWindow* aParent, const wxColour& aGlowColor ) :
        wxPanel( aParent, wxID_ANY ),
        m_providerChoice( nullptr ),
        m_modelChoice( nullptr ),
        m_providerLabel( nullptr ),
        m_modelLabel( nullptr ),
        m_statusLabel( nullptr ),
        m_settingsButton( nullptr ),
        m_glowColor( aGlowColor )
{
    // Without this the panel keeps the default light system background and shows up as a
    // white strip across an otherwise dark dialog.
    SetBackgroundColour( AI_COLORS::BG_DARK );

    wxBoxSizer* rowSizer = new wxBoxSizer( wxHORIZONTAL );

    m_providerLabel = new AI_TRANSPARENT_LABEL( this, wxID_ANY, wxT( "PROVIDER:" ) );
    m_providerLabel->SetForegroundColour( AI_COLORS::NEON_YELLOW );
    rowSizer->Add( m_providerLabel, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, AI_SPACING::SM );

    m_providerChoice = AI_UI::CreateStyledChoice( this, 150 );
    rowSizer->Add( m_providerChoice, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, AI_SPACING::MD );

    m_modelLabel = new AI_TRANSPARENT_LABEL( this, wxID_ANY, wxT( "MODEL:" ) );
    m_modelLabel->SetForegroundColour( AI_COLORS::NEON_YELLOW );
    rowSizer->Add( m_modelLabel, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, AI_SPACING::SM );

    m_modelChoice = AI_UI::CreateStyledChoice( this, 200 );
    rowSizer->Add( m_modelChoice, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, AI_SPACING::MD );

    m_settingsButton = new AI_NEON_BUTTON( this, wxID_ANY, wxT( "CONFIG" ), aGlowColor );
    m_settingsButton->SetMinSize( wxSize( 80, 30 ) );
    rowSizer->Add( m_settingsButton, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, AI_SPACING::MD );

    m_statusLabel = new AI_TRANSPARENT_LABEL( this, wxID_ANY, wxEmptyString );
    m_statusLabel->SetForegroundColour( AI_COLORS::TEXT_SECONDARY );
    rowSizer->Add( m_statusLabel, 0, wxALIGN_CENTER_VERTICAL );

    SetSizerAndFit( rowSizer );

    Bind( wxEVT_CHOICE, &PANEL_AI_PROVIDER::OnProviderChanged, this, m_providerChoice->GetId() );
    Bind( wxEVT_CHOICE, &PANEL_AI_PROVIDER::OnModelChanged, this, m_modelChoice->GetId() );
    Bind( wxEVT_BUTTON, &PANEL_AI_PROVIDER::OnSettingsClick, this, m_settingsButton->GetId() );

    PopulateProviders();
    PopulateModels();
    UpdateProviderStatus();
}


void PANEL_AI_PROVIDER::SetControlsEnabled( bool enabled )
{
    if( m_providerChoice )
        m_providerChoice->Enable( enabled );

    if( m_modelChoice )
        m_modelChoice->Enable( enabled );

    if( m_settingsButton )
        m_settingsButton->SetEnabled( enabled );
}


void PANEL_AI_PROVIDER::PopulateProviders()
{
    m_providerChoice->Clear();

    AI_PROVIDER_MANAGER& mgr = AI_PROVIDER_MANAGER::Instance();
    auto providers = mgr.GetAvailableProviders();

    int currentIdx = 0;
    int idx = 0;
    AI_PROVIDER_TYPE currentType = mgr.GetCurrentType();

    for( const auto& [type, name] : providers )
    {
        m_providerChoice->Append( name,
                                  new wxStringClientData(
                                          wxString::Format( wxT( "%d" ),
                                                            static_cast<int>( type ) ) ) );
        if( type == currentType )
            currentIdx = idx;
        idx++;
    }

    if( m_providerChoice->GetCount() > 0 )
        m_providerChoice->SetSelection( currentIdx );
}


void PANEL_AI_PROVIDER::PopulateModels()
{
    m_modelChoice->Clear();

    AI_PROVIDER_MANAGER& mgr = AI_PROVIDER_MANAGER::Instance();
    auto provider = mgr.GetCurrentProvider();

    if( !provider )
        return;

    auto models = provider->GetAvailableModels();
    wxString currentModel = provider->GetConfig().model;
    if( currentModel.IsEmpty() )
        currentModel = provider->GetDefaultModel();

    int currentIdx = 0;
    int idx = 0;

    for( const wxString& model : models )
    {
        m_modelChoice->Append( model );
        if( model == currentModel )
            currentIdx = idx;
        idx++;
    }

    if( m_modelChoice->GetCount() > 0 )
        m_modelChoice->SetSelection( currentIdx );
}


void PANEL_AI_PROVIDER::UpdateProviderStatus()
{
    AI_PROVIDER_MANAGER& mgr = AI_PROVIDER_MANAGER::Instance();
    auto provider = mgr.GetCurrentProvider();

    if( !provider )
    {
        m_statusLabel->SetForegroundColour( AI_COLORS::STATUS_WARN );
        m_statusLabel->SetLabel( wxT( "NO PROVIDER" ) );
        return;
    }

    bool configured = provider->IsConfigured();
    bool supportsVision = provider->SupportsVision();

    wxString status = provider->GetName();
    status += wxT( " | " );

    if( configured )
    {
        status += wxT( "CONFIGURED" );
        if( supportsVision )
            status += wxT( " | VISION" );
        m_statusLabel->SetForegroundColour( AI_COLORS::STATUS_OK );
    }
    else
    {
        status += wxT( "API KEY NEEDED" );
        m_statusLabel->SetForegroundColour( AI_COLORS::STATUS_WARN );
    }

    m_statusLabel->SetLabel( status );
}


void PANEL_AI_PROVIDER::OnProviderChanged( wxCommandEvent& )
{
    int sel = m_providerChoice->GetSelection();
    if( sel == wxNOT_FOUND )
        return;

    wxStringClientData* data =
            static_cast<wxStringClientData*>(
                    m_providerChoice->GetClientObject( sel ) );
    if( !data )
        return;

    long typeVal;
    if( !data->GetData().ToLong( &typeVal ) )
        return;

    AI_PROVIDER_TYPE type = static_cast<AI_PROVIDER_TYPE>( typeVal );
    AI_PROVIDER_MANAGER& mgr = AI_PROVIDER_MANAGER::Instance();
    mgr.SetCurrentProvider( type );

    PopulateModels();
    UpdateProviderStatus();
}


void PANEL_AI_PROVIDER::OnModelChanged( wxCommandEvent& )
{
    int sel = m_modelChoice->GetSelection();
    if( sel == wxNOT_FOUND )
        return;

    wxString model = m_modelChoice->GetString( sel );

    AI_PROVIDER_MANAGER& mgr = AI_PROVIDER_MANAGER::Instance();
    auto provider = mgr.GetCurrentProvider();

    if( provider )
    {
        AI_PROVIDER_CONFIG cfg = provider->GetConfig();
        cfg.model = model;
        provider->Configure( cfg );
        mgr.SaveSettings();
    }

    UpdateProviderStatus();
}


void PANEL_AI_PROVIDER::OnSettingsClick( wxCommandEvent& )
{
    AI_PROVIDER_MANAGER& mgr = AI_PROVIDER_MANAGER::Instance();
    auto provider = mgr.GetCurrentProvider();

    if( !provider )
    {
        wxMessageBox( wxT( "No provider selected." ), wxT( "Settings" ),
                      wxOK | wxICON_WARNING, this );
        return;
    }

    AI_PROVIDER_TYPE currentType = mgr.GetCurrentType();
    AI_PROVIDER_CONFIG cfg = provider->GetConfig();

    AI_PROVIDER_SETTINGS_DIALOG dlg( this, provider->GetName(), currentType, cfg, m_glowColor );

    if( dlg.ShowModal() == wxID_OK )
    {
        mgr.ConfigureProvider( currentType, dlg.GetConfig() );
        UpdateProviderStatus();
    }
}
