import sys
from pathlib import Path


def read_text(path: Path):
    data = path.read_bytes()
    nl = "\r\n" if b"\r\n" in data else "\n"
    try:
        text = data.decode("utf-8")
    except UnicodeDecodeError:
        text = data.decode("utf-8", errors="replace")
    return text, nl


def write_text(path: Path, text: str):
    path.write_bytes(text.encode("utf-8"))


def replace_once(path: Path, old: str, new: str, label: str):
    text, nl = read_text(path)

    if old not in text:
        raise RuntimeError(f"[{label}] pattern not found in {path}")

    if text.count(old) != 1:
        raise RuntimeError(f"[{label}] pattern occurs {text.count(old)} times in {path}; expected 1")

    text2 = text.replace(old, new, 1)
    write_text(path, text2)
    print(f"OK  {label}: {path}")


def insert_after_once(path: Path, marker: str, insert: str, label: str):
    text, nl = read_text(path)

    if marker not in text:
        raise RuntimeError(f"[{label}] marker not found in {path}")

    if text.count(marker) != 1:
        raise RuntimeError(f"[{label}] marker occurs {text.count(marker)} times in {path}; expected 1")

    text2 = text.replace(marker, marker + insert, 1)
    write_text(path, text2)
    print(f"OK  {label}: {path}")


ROOT = Path(r"C:/Users/juanf/Desktop/Claude/Kicad_Chatgpt/kicad-source")

# -----------------------------
# dialog_doc_generator.cpp
# -----------------------------
DOC = ROOT / "eeschema/dialogs/dialog_doc_generator.cpp"
text, nl = read_text(DOC)

# Insert token mismatch guard after yield before thread.
old = f"std::shared_ptr<std::atomic<bool>> alive = m_alive;{nl}    wxYield();{nl}{nl}    std::thread("
new = (
    f"std::shared_ptr<std::atomic<bool>> alive = m_alive;{nl}"
    f"    wxYield();{nl}{nl}"
    f"    if( token != m_requestToken.load() ){nl}"
    f"        return;{nl}{nl}"
    f"    std::thread("
)
replace_once(DOC, old, new, "DocGen-token-check")

# Re-enable controls on completion (CallAfter).
marker = f"            m_queryInProgress = false;{nl}{nl}"
insert = (
    f"            if( m_aiProviderPanel ){nl}"
    f"                m_aiProviderPanel->SetControlsEnabled( true );{nl}{nl}"
    f"            if( m_aiContextPanel ){nl}"
    f"                m_aiContextPanel->SetControlsEnabled( true );{nl}{nl}"
    f"            if( m_docTypeChoice ){nl}"
    f"                m_docTypeChoice->Enable( true );{nl}{nl}"
    f"            if( m_includeImageCheck ){nl}"
    f"                m_includeImageCheck->Enable( true );{nl}{nl}"
    f"            if( m_includeBomCheck ){nl}"
    f"                m_includeBomCheck->Enable( true );{nl}{nl}"
    f"            if( m_includeNetlistCheck ){nl}"
    f"                m_includeNetlistCheck->Enable( true );{nl}{nl}"
)
# Only insert if not already present.
text, nl = read_text(DOC)
if "m_includeNetlistCheck->Enable( true );" not in text:
    insert_after_once(DOC, marker, insert, "DocGen-reenable")
else:
    print("SKIP DocGen-reenable: already present")

# -----------------------------
# dialog_ask_gemini.cpp
# -----------------------------
ASK = ROOT / "eeschema/dialogs/dialog_ask_gemini.cpp"
text, nl = read_text(ASK)

# Move query guard earlier (before first wxYield) + add cancel check.
old = (
    f"    if( m_askButton ){nl}"
    f"        m_askButton->SetLabel( wxT( \"CANCEL\" ) );{nl}{nl}"
    f"    wxYield();{nl}"
)
new = (
    f"    if( m_askButton ){nl}"
    f"        m_askButton->SetLabel( wxT( \"CANCEL\" ) );{nl}{nl}"
    f"    m_queryInProgress = true;{nl}"
    f"    std::uint64_t token = ++m_requestToken;{nl}"
    f"    std::shared_ptr<std::atomic<bool>> alive = m_alive;{nl}{nl}"
    f"    wxYield();{nl}{nl}"
    f"    if( token != m_requestToken.load() ){nl}"
    f"        return;{nl}"
)
replace_once(ASK, old, new, "AskGemini-guard-early")

# Remove later duplicate guard and replace with token check after second wxYield.
old = (
    f"    wxYield();{nl}{nl}"
    f"    m_queryInProgress = true;{nl}"
    f"    std::uint64_t token = ++m_requestToken;{nl}"
    f"    std::shared_ptr<std::atomic<bool>> alive = m_alive;{nl}{nl}"
    f"    std::thread("
)
new = (
    f"    wxYield();{nl}{nl}"
    f"    if( token != m_requestToken.load() ){nl}"
    f"        return;{nl}{nl}"
    f"    std::thread("
)
replace_once(ASK, old, new, "AskGemini-second-yield-token-check")

# Re-enable provider/context on completion.
marker = f"            m_queryInProgress = false;{nl}{nl}"
insert = (
    f"            if( m_aiProviderPanel ){nl}"
    f"                m_aiProviderPanel->SetControlsEnabled( true );{nl}{nl}"
    f"            if( m_aiContextPanel ){nl}"
    f"                m_aiContextPanel->SetControlsEnabled( true );{nl}{nl}"
)
text, nl = read_text(ASK)
if "m_aiProviderPanel->SetControlsEnabled( true );" not in text[text.find("m_queryInProgress = false;"):text.find("m_queryInProgress = false;")+400]:
    insert_after_once(ASK, marker, insert, "AskGemini-reenable")
else:
    print("SKIP AskGemini-reenable: already present")

# -----------------------------
# dialog_bom_optimizer.cpp
# -----------------------------
BOM = ROOT / "eeschema/dialogs/dialog_bom_optimizer.cpp"
text, nl = read_text(BOM)

# Fix flicker: buffer + erase background suppression in BOM_SYNTHWAVE_PANEL.
# 1) Add erase background bind
old = f"        SetBackgroundStyle( wxBG_STYLE_PAINT );{nl}        Bind( wxEVT_PAINT, &BOM_SYNTHWAVE_PANEL::OnPaint, this );{nl}"
new = (
    f"        SetBackgroundStyle( wxBG_STYLE_PAINT );{nl}"
    f"        Bind( wxEVT_PAINT, &BOM_SYNTHWAVE_PANEL::OnPaint, this );{nl}"
    f"        Bind( wxEVT_ERASE_BACKGROUND, []( wxEraseEvent& ) {} );{nl}"
)
if old in text:
    replace_once(BOM, old, new, "BOMPanel-erasebg")
else:
    print("SKIP BOMPanel-erasebg: already present")

# 2) Use buffered paint DC
text, nl = read_text(BOM)
old = f"        wxPaintDC dc( this );{nl}"
new = f"        wxBufferedPaintDC dc( this );{nl}"
# Only replace the first BOM_SYNTHWAVE_PANEL occurrence (there are other wxPaintDC in file)
# Target the OnPaint in BOM_SYNTHWAVE_PANEL by looking for the exact line with 8 spaces indent.
if old in text:
    # Replace only the first occurrence of that exact line.
    text2 = text.replace(old, new, 1)
    write_text(BOM, text2)
    print(f"OK  BOMPanel-buffered: {BOM}")
else:
    raise RuntimeError("[BOMPanel-buffered] expected wxPaintDC line not found")

# 3) Stop forcing background repaint every timer tick
text, nl = read_text(BOM)
old = f"    void SetAnimationPhase( float phase ) {{ m_animPhase = phase; Refresh(); }}{nl}"
new = f"    void SetAnimationPhase( float phase ) {{ m_animPhase = phase; }}{nl}"
if old in text:
    replace_once(BOM, old, new, "BOMPanel-no-refresh")
else:
    print("SKIP BOMPanel-no-refresh: already patched")

# Improve BOM_NEON_BUTTON buffering + erase background
text, nl = read_text(BOM)
old = f"        SetBackgroundStyle( wxBG_STYLE_PAINT );{nl}        Bind( wxEVT_PAINT, &BOM_NEON_BUTTON::OnPaint, this );{nl}"
new = (
    f"        SetBackgroundStyle( wxBG_STYLE_PAINT );{nl}"
    f"        Bind( wxEVT_PAINT, &BOM_NEON_BUTTON::OnPaint, this );{nl}"
    f"        Bind( wxEVT_ERASE_BACKGROUND, []( wxEraseEvent& ) {} );{nl}"
)
if old in text:
    replace_once(BOM, old, new, "BOMButton-erasebg")
else:
    print("SKIP BOMButton-erasebg: already present")

text, nl = read_text(BOM)
old = f"        wxPaintDC dc( this );{nl}"
# There are multiple wxPaintDC uses; the second class BOM_NEON_BUTTON comes after the panel,
# so the first replacement already changed the panel. Replace the next occurrence.
idx1 = text.find(old)
if idx1 == -1:
    raise RuntimeError("[BOMButton-buffered] wxPaintDC not found")
# Find second occurrence
idx2 = text.find(old, idx1 + len(old))
if idx2 == -1:
    raise RuntimeError("[BOMButton-buffered] second wxPaintDC not found")
text2 = text[:idx2] + new + text[idx2+len(old):]
write_text(BOM, text2)
print(f"OK  BOMButton-buffered: {BOM}")

# Add early guard before first wxYield + token check.
text, nl = read_text(BOM)
old = f"    m_progressBarNew->SetIndeterminate( true );{nl}    wxYield();{nl}{nl}    wxString bomData = ExtractBOMData();{nl}"
new = (
    f"    m_progressBarNew->SetIndeterminate( true );{nl}"
    f"    if( analyzeBtn ){nl}"
    f"    {{{nl}"
    f"        analyzeBtn->SetLabel( wxT( \"CANCEL\" ) );{nl}"
    f"        analyzeBtn->SetEnabled( true );{nl}"
    f"    }}{nl}{nl}"
    f"    m_queryInProgress = true;{nl}"
    f"    std::uint64_t token = ++m_requestToken;{nl}"
    f"    std::shared_ptr<std::atomic<bool>> alive = m_alive;{nl}"
    f"    wxYield();{nl}{nl}"
    f"    if( token != m_requestToken.load() ){nl}"
    f"        return;{nl}{nl}"
    f"    wxString bomData = ExtractBOMData();{nl}"
)
replace_once(BOM, old, new, "BOM-guard-early")

# Replace second yield guard block with token check.
text, nl = read_text(BOM)
old = (
    f"    wxYield();{nl}{nl}"
    f"    m_queryInProgress = true;{nl}"
    f"    std::uint64_t token = ++m_requestToken;{nl}"
    f"    std::shared_ptr<std::atomic<bool>> alive = m_alive;{nl}{nl}"
    f"    std::thread("
)
new = (
    f"    wxYield();{nl}{nl}"
    f"    if( token != m_requestToken.load() ){nl}"
    f"        return;{nl}{nl}"
    f"    std::thread("
)
replace_once(BOM, old, new, "BOM-second-yield-token-check")

# Re-enable provider/context + checkboxes on completion.
marker = f"            m_queryInProgress = false;{nl}{nl}"
insert = (
    f"            if( m_aiProviderPanel ){nl}"
    f"                m_aiProviderPanel->SetControlsEnabled( true );{nl}{nl}"
    f"            if( m_aiContextPanel ){nl}"
    f"                m_aiContextPanel->SetControlsEnabled( true );{nl}{nl}"
    f"            if( m_chkConsolidate ) m_chkConsolidate->Enable( true );{nl}"
    f"            if( m_chkCostOptimize ) m_chkCostOptimize->Enable( true );{nl}"
    f"            if( m_chkAvailability ) m_chkAvailability->Enable( true );{nl}"
    f"            if( m_chkObsolete ) m_chkObsolete->Enable( true );{nl}{nl}"
)
text, nl = read_text(BOM)
if "m_chkObsolete ) m_chkObsolete->Enable( true );" not in text[text.find("m_queryInProgress = false;"):text.find("m_queryInProgress = false;")+500]:
    insert_after_once(BOM, marker, insert, "BOM-reenable")
else:
    print("SKIP BOM-reenable: already present")

# -----------------------------
# dialog_design_review.cpp
# -----------------------------
REV = ROOT / "eeschema/dialogs/dialog_design_review.cpp"
text, nl = read_text(REV)

# Early guard before first yield + token check.
old = f"    m_progressBarNew->SetIndeterminate( true );{nl}    wxYield();{nl}{nl}    wxString context = ExtractSchematicContext();{nl}"
new = (
    f"    m_progressBarNew->SetIndeterminate( true );{nl}"
    f"    if( generateBtn ){nl}"
    f"    {{{nl}"
    f"        generateBtn->SetLabel( wxT( \"CANCEL\" ) );{nl}"
    f"        generateBtn->SetEnabled( true );{nl}"
    f"    }}{nl}{nl}"
    f"    m_queryInProgress = true;{nl}"
    f"    std::uint64_t token = ++m_requestToken;{nl}"
    f"    std::shared_ptr<std::atomic<bool>> alive = m_alive;{nl}"
    f"    wxYield();{nl}{nl}"
    f"    if( token != m_requestToken.load() ){nl}"
    f"        return;{nl}{nl}"
    f"    wxString context = ExtractSchematicContext();{nl}"
)
replace_once(REV, old, new, "DesignReview-guard-early")

# Replace second yield guard block with token check.
text, nl = read_text(REV)
old = (
    f"    wxYield();{nl}{nl}"
    f"    m_queryInProgress = true;{nl}"
    f"    std::uint64_t token = ++m_requestToken;{nl}"
    f"    std::shared_ptr<std::atomic<bool>> alive = m_alive;{nl}{nl}"
    f"    std::thread("
)
new = (
    f"    wxYield();{nl}{nl}"
    f"    if( token != m_requestToken.load() ){nl}"
    f"        return;{nl}{nl}"
    f"    std::thread("
)
replace_once(REV, old, new, "DesignReview-second-yield-token-check")

# Re-enable provider/context + circuit type on completion.
marker = f"            m_queryInProgress = false;{nl}{nl}"
insert = (
    f"            if( m_aiProviderPanel ){nl}"
    f"                m_aiProviderPanel->SetControlsEnabled( true );{nl}{nl}"
    f"            if( m_aiContextPanel ){nl}"
    f"                m_aiContextPanel->SetControlsEnabled( true );{nl}{nl}"
    f"            if( m_circuitType ){nl}"
    f"                m_circuitType->Enable( true );{nl}{nl}"
)
text, nl = read_text(REV)
if "m_circuitType->Enable( true );" not in text[text.find("m_queryInProgress = false;"):text.find("m_queryInProgress = false;")+400]:
    insert_after_once(REV, marker, insert, "DesignReview-reenable")
else:
    print("SKIP DesignReview-reenable: already present")

# -----------------------------
# dialog_power_analysis.cpp
# -----------------------------
PWR = ROOT / "eeschema/dialogs/dialog_power_analysis.cpp"
text, nl = read_text(PWR)

# Insert provider validation right after cancel block (before disabling panels)
marker = f"    }{nl}{nl}    if( m_aiProviderPanel )"
if marker in text:
    insert = (
        f"    AI_PROVIDER_MANAGER& manager = AI_PROVIDER_MANAGER::Instance();{nl}"
        f"    auto provider = manager.GetCurrentProvider();{nl}{nl}"
        f"    if( !provider ){nl}"
        f"    {{{nl}"
        f"        m_analysisOutput->SetValue( wxT( \"ERROR: No AI provider configured.\\n\\nPlease configure an AI provider in the AI Assistant dialog first.\" ) );{nl}"
        f"        m_statusIndicator->SetStatus( AI_STATUS_INDICATOR::ERROR_STATUS, wxT( \"NO PROVIDER\" ) );{nl}"
        f"        m_progressBarNew->SetIndeterminate( false );{nl}"
        f"        m_progressBarNew->SetProgress( 0 );{nl}"
        f"        return;{nl}"
        f"    }}{nl}{nl}"
        f"    if( !provider->IsConfigured() ){nl}"
        f"    {{{nl}"
        f"        m_analysisOutput->SetValue( wxString::Format( wxT( \"Error: %s is not configured.\\n\\nPlease set your API key in Tools > AI Assistant > CONFIG.\" ),{nl}"
        f"                                                     provider->GetName() ) );{nl}"
        f"        m_statusIndicator->SetStatus( AI_STATUS_INDICATOR::ERROR_STATUS, wxT( \"NOT CONFIGURED\" ) );{nl}"
        f"        m_progressBarNew->SetIndeterminate( false );{nl}"
        f"        m_progressBarNew->SetProgress( 0 );{nl}"
        f"        return;{nl}"
        f"    }}{nl}{nl}"
    )
    if "auto provider = manager.GetCurrentProvider();" not in text[text.find(marker)-300:text.find(marker)+50]:
        text2 = text.replace(marker, insert + f"    if( m_aiProviderPanel )", 1)
        write_text(PWR, text2)
        print(f"OK  Power-provider-check: {PWR}")
    else:
        print("SKIP Power-provider-check: already present")
else:
    raise RuntimeError("[Power-provider-check] insertion marker not found")

# Remove old provider check block later in function.
text, nl = read_text(PWR)
old_block = (
    f"    AI_PROVIDER_MANAGER& manager = AI_PROVIDER_MANAGER::Instance();{nl}"
    f"    auto provider = manager.GetCurrentProvider();{nl}{nl}"
    f"    if( !provider || !provider->IsConfigured() ){nl}"
    f"    {{{nl}"
    f"        m_analysisOutput->SetValue( wxT( \"ERROR: No AI provider configured.\\n\\nPlease configure an AI provider in the AI Assistant dialog first.\" ) );{nl}"
    f"        m_statusIndicator->SetStatus( AI_STATUS_INDICATOR::ERROR_STATUS, wxT( \"NO PROVIDER\" ) );{nl}"
    f"        m_progressBarNew->SetIndeterminate( false );{nl}"
    f"        m_progressBarNew->SetProgress( 0 );{nl}"
    f"        return;{nl}"
    f"    }}{nl}{nl}"
)
if old_block in text:
    text2 = text.replace(old_block, "", 1)
    write_text(PWR, text2)
    print(f"OK  Power-remove-old-check: {PWR}")
else:
    print("SKIP Power-remove-old-check: block not found (already removed?)")

# Early guard before first yield + token check.
text, nl = read_text(PWR)
old = f"    m_progressBarNew->SetIndeterminate( true );{nl}    wxYield();{nl}{nl}    wxString powerData = ExtractPowerData();{nl}"
new = (
    f"    m_progressBarNew->SetIndeterminate( true );{nl}"
    f"    PWR_NEON_BUTTON* analyzeBtnStart = dynamic_cast<PWR_NEON_BUTTON*>( m_analyzeBtn );{nl}"
    f"    if( analyzeBtnStart ){nl}"
    f"    {{{nl}"
    f"        analyzeBtnStart->SetLabel( wxT( \"CANCEL\" ) );{nl}"
    f"        analyzeBtnStart->SetEnabled( true );{nl}"
    f"    }}{nl}{nl}"
    f"    m_queryInProgress = true;{nl}"
    f"    std::uint64_t token = ++m_requestToken;{nl}"
    f"    std::shared_ptr<std::atomic<bool>> alive = m_alive;{nl}"
    f"    wxYield();{nl}{nl}"
    f"    if( token != m_requestToken.load() ){nl}"
    f"        return;{nl}{nl}"
    f"    wxString powerData = ExtractPowerData();{nl}"
)
replace_once(PWR, old, new, "Power-guard-early")

# Replace second yield guard block with token check.
text, nl = read_text(PWR)
old = (
    f"    wxYield();{nl}{nl}"
    f"    m_queryInProgress = true;{nl}"
    f"    std::uint64_t token = ++m_requestToken;{nl}"
    f"    std::shared_ptr<std::atomic<bool>> alive = m_alive;{nl}{nl}"
    f"    std::thread("
)
new = (
    f"    wxYield();{nl}{nl}"
    f"    if( token != m_requestToken.load() ){nl}"
    f"        return;{nl}{nl}"
    f"    std::thread("
)
replace_once(PWR, old, new, "Power-second-yield-token-check")

# Re-enable provider/context on completion.
marker = f"            m_queryInProgress = false;{nl}{nl}"
insert = (
    f"            if( m_aiProviderPanel ){nl}"
    f"                m_aiProviderPanel->SetControlsEnabled( true );{nl}{nl}"
    f"            if( m_aiContextPanel ){nl}"
    f"                m_aiContextPanel->SetControlsEnabled( true );{nl}{nl}"
)
text, nl = read_text(PWR)
if "m_aiProviderPanel->SetControlsEnabled( true );" not in text[text.find("m_queryInProgress = false;"):text.find("m_queryInProgress = false;")+400]:
    insert_after_once(PWR, marker, insert, "Power-reenable")
else:
    print("SKIP Power-reenable: already present")

# -----------------------------
# ai_provider_gemini.cpp
# -----------------------------
GEM = ROOT / "eeschema/ai/ai_provider_gemini.cpp"
text, nl = read_text(GEM)

# Add includes for rate limiter / backoff if missing.
if "#include <thread>" not in text:
    insert_after_once(GEM, f"#include <cstdlib>{nl}", f"#include <chrono>{nl}#include <deque>{nl}#include <mutex>{nl}#include <thread>{nl}", "Gemini-includes")
else:
    print("SKIP Gemini-includes: already present")

text, nl = read_text(GEM)

# Insert rate limiter helper near top (after WriteCallback).
marker = f"static size_t WriteCallback( void* contents, size_t size, size_t nmemb, std::string* userp ){nl}"
# We insert after the end of WriteCallback function, which ends with '}' followed by newline.
end_marker = f"}}{nl}{nl}"
# Find first occurrence of end_marker after WriteCallback.
idx = text.find(marker)
if idx == -1:
    raise RuntimeError("[Gemini-rate-helper] WriteCallback not found")
idx_end = text.find(end_marker, idx)
if idx_end == -1:
    raise RuntimeError("[Gemini-rate-helper] end of WriteCallback not found")
insert_pos = idx_end + len(end_marker)
helper = (
    f"namespace\n{{{nl}"
    f"    constexpr int GEMINI_MAX_REQUESTS_PER_MINUTE = 12; // conservative default to avoid 429s{nl}"
    f"    constexpr auto GEMINI_WINDOW = std::chrono::seconds( 60 );{nl}"
    f"    std::mutex g_geminiRateMutex;{nl}"
    f"    std::deque<std::chrono::steady_clock::time_point> g_geminiRequestTimes;{nl}{nl}"
    f"    void EnforceGeminiRateLimit()\n    {{{nl}"
    f"        using clock = std::chrono::steady_clock;{nl}"
    f"        while( true ){nl}"
    f"        {{{nl}"
    f"            std::unique_lock<std::mutex> lock( g_geminiRateMutex );{nl}"
    f"            auto now = clock::now();{nl}"
    f"            while( !g_geminiRequestTimes.empty() && now - g_geminiRequestTimes.front() >= GEMINI_WINDOW ){nl}"
    f"                g_geminiRequestTimes.pop_front();{nl}{nl}"
    f"            if( static_cast<int>( g_geminiRequestTimes.size() ) < GEMINI_MAX_REQUESTS_PER_MINUTE ){nl}"
    f"            {{{nl}"
    f"                g_geminiRequestTimes.push_back( now );{nl}"
    f"                return;{nl}"
    f"            }}{nl}{nl}"
    f"            auto waitFor = GEMINI_WINDOW - ( now - g_geminiRequestTimes.front() );{nl}"
    f"            lock.unlock();{nl}"
    f"            std::this_thread::sleep_for( waitFor + std::chrono::milliseconds( 50 ) );{nl}"
    f"        }}{nl}"
    f"    }}{nl}"
    f"}} // namespace{nl}{nl}"
)
if "EnforceGeminiRateLimit" not in text:
    text2 = text[:insert_pos] + helper + text[insert_pos:]
    write_text(GEM, text2)
    print(f"OK  Gemini-rate-helper: {GEM}")
else:
    print("SKIP Gemini-rate-helper: already present")

# Wrap curl request with rate limit + retry on HTTP 429.
text, nl = read_text(GEM)

# Replace the single-shot perform block with a retry loop.
old = (
    f"    // Perform request{nl}"
    f"    CURLcode res = curl_easy_perform( curl );{nl}"
    f"    curl_slist_free_all( headers );{nl}"
    f"    curl_easy_cleanup( curl );{nl}{nl}"
    f"    if( res != CURLE_OK ){nl}"
    f"    {{{nl}"
    f"        response.error = wxString::Format( wxT( \"HTTP request failed: %s\" ), curl_easy_strerror( res ) );{nl}"
    f"        return response;{nl}"
    f"    }}{nl}{nl}"
)
if old in text:
    new = (
        f"    // Perform request (rate-limited + retry on 429){nl}"
        f"    long httpCode = 0;{nl}"
        f"    CURLcode res = CURLE_OK;{nl}"
        f"    const int maxAttempts = 3;{nl}"
        f"    for( int attempt = 0; attempt < maxAttempts; ++attempt ){nl}"
        f"    {{{nl}"
        f"        EnforceGeminiRateLimit();{nl}"
        f"        responseStr.clear();{nl}"
        f"        res = curl_easy_perform( curl );{nl}"
        f"        curl_easy_getinfo( curl, CURLINFO_RESPONSE_CODE, &httpCode );{nl}"
        f"{nl}"
        f"        if( res == CURLE_OK && httpCode != 429 ){nl}"
        f"            break;{nl}{nl}"
        f"        // Retry on transport errors or 429 (rate limited).{nl}"
        f"        if( attempt < maxAttempts - 1 ){nl}"
        f"        {{{nl}"
        f"            int backoffMs = 500 * ( 1 << attempt );{nl}"
        f"            std::this_thread::sleep_for( std::chrono::milliseconds( backoffMs ) );{nl}"
        f"            continue;{nl}"
        f"        }}{nl}"
        f"    }}{nl}{nl}"
        f"    curl_slist_free_all( headers );{nl}"
        f"    curl_easy_cleanup( curl );{nl}{nl}"
        f"    if( res != CURLE_OK ){nl}"
        f"    {{{nl}"
        f"        response.error = wxString::Format( wxT( \"HTTP request failed: %s\" ), curl_easy_strerror( res ) );{nl}"
        f"        return response;{nl}"
        f"    }}{nl}{nl}"
        f"    if( httpCode == 429 ){nl}"
        f"    {{{nl}"
        f"        response.error = wxT( \"Gemini API Error: Resource exhausted (429 Too Many Requests). Please try again later.\" );{nl}"
        f"        return response;{nl}"
        f"    }}{nl}{nl}"
    )
    text2 = text.replace(old, new, 1)
    write_text(GEM, text2)
    print(f"OK  Gemini-retry-429: {GEM}")
else:
    print("SKIP Gemini-retry-429: perform block not found (already patched?)")

print("DONE")
