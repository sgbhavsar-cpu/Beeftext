/// \file
/// \brief Implementation of the suggestion popup.


#include "stdafx.h"
#include "SuggestionPopup.h"
#include "Rich/RichContent.h"
#include "Combo/ComboManager.h"
#include "Group/Group.h"
#include "BeeftextUtils.h"
#include "InputManager.h"
#include "Preferences/PreferencesManager.h"


//****************************************************************************************************************************************************
/// \return The only allowed instance of the class
//****************************************************************************************************************************************************
SuggestionPopup &SuggestionPopup::instance() {
    static SuggestionPopup inst;
    return inst;
}


//****************************************************************************************************************************************************
//
//****************************************************************************************************************************************************
SuggestionPopup::SuggestionPopup()
    : QListWidget(nullptr) {
    this->setWindowFlags(Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::WindowDoesNotAcceptFocus);
    this->setAttribute(Qt::WA_ShowWithoutActivating);
    this->setFocusPolicy(Qt::NoFocus);
    this->setIconSize(QSize(48, 30));
    this->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    this->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    connect(this, &QListWidget::itemClicked, this, [this] { this->accept(); });
}


//****************************************************************************************************************************************************
/// \param[in] word The word being typed.
//****************************************************************************************************************************************************
void SuggestionPopup::suggest(QString const &word) {
    PreferencesManager const &prefs = PreferencesManager::instance();
    // activeWindow() is set when the user is typing in Beeftext itself (picker window, dialogs...)
    if (QApplication::activeWindow() || !prefs.suggestionsEnabled() || word.size() < prefs.suggestionMinChars()) {
        this->dismiss();
        return;
    }
    QString const exe = getActiveExecutableFileName();
    QList<SpCombo> hits;
    for (SpCombo const &c: ComboManager::instance().comboListRef()) {
        if (!c || !c->isUsable())
            continue;
        SpGroup const g = c->group();
        if (g && !g->suggestedIn(exe))
            continue;
        // prefix of the keyword only; an exact match is expanded by the normal engine
        if (c->keyword().size() > word.size() && c->keyword().startsWith(word, Qt::CaseInsensitive))
            hits.append(c);
    }
    if (hits.isEmpty()) {
        this->dismiss();
        return;
    }
    // most recently used first, never used combos (invalid date) last, ties by shortest keyword
    std::stable_sort(hits.begin(), hits.end(), [](SpCombo const &a, SpCombo const &b) {
        QDateTime const ta = a->lastUseDateTime(), tb = b->lastUseDateTime();
        return ta != tb ? ta > tb : a->keyword().size() < b->keyword().size();
    });
    word_ = word;
    this->clear();
    combos_.clear();
    for (auto const &h: hits.mid(0, prefs.suggestionMaxItems())) {
        QString snippet = h->displaySnippet().simplified();
        if (snippet.size() > 50)
            snippet = snippet.left(50) + "...";
        this->addItem(QString("%1   %2").arg(h->keyword(), snippet));
        combos_.append(h);
        if (auto const rich = h->rich(); rich && !h->isSecret() && rich->hasImage() && !rich->hasText())
            this->item(this->count() - 1)->setIcon(QIcon(QPixmap::fromImage(rich->thumbnail())));
    }
    this->setCurrentRow(0);
    this->resize(360, this->sizeHintForRow(0) * this->count() + 6);
    this->placeAtCaret();
    this->show();
}


//****************************************************************************************************************************************************
//
//****************************************************************************************************************************************************
void SuggestionPopup::dismiss() {
    if (this->isVisible())
        this->hide();
    combos_.clear();
}


//****************************************************************************************************************************************************
/// \return true if suggestions are currently showing.
//****************************************************************************************************************************************************
bool SuggestionPopup::isActive() const {
    return this->isVisible() && !combos_.isEmpty();
}


//****************************************************************************************************************************************************
/// \param[in] vk The virtual key code.
/// \return true if the key was consumed, in which case it must not reach the target application.
//****************************************************************************************************************************************************
bool SuggestionPopup::handleKey(quint32 vk) {
    if (!this->isActive())
        return false;
    // Alt+Tab, Ctrl+Tab, Shift+Tab, Ctrl+Enter... belong to the system or the target application
    for (int const mod: { VK_CONTROL, VK_MENU, VK_SHIFT, VK_LWIN, VK_RWIN })
        if (GetAsyncKeyState(mod) & 0x8000)
            return false;
    qint32 const row = this->currentRow(), n = this->count();
    switch (vk) {
    case VK_DOWN: this->setCurrentRow((row + 1) % n); return true;
    case VK_UP: this->setCurrentRow((row + n - 1) % n); return true;
    case VK_TAB:
    case VK_RETURN: QTimer::singleShot(0, this, &SuggestionPopup::accept); return true; // not from inside the hook
    case VK_ESCAPE: this->dismiss(); return true;
    default: return false;
    }
}


//****************************************************************************************************************************************************
//
//****************************************************************************************************************************************************
void SuggestionPopup::accept() {
    qint32 const row = this->currentRow();
    if (row < 0 || row >= combos_.size())
        return;
    SpCombo const combo = combos_[row];
    QString const typed = word_;
    this->dismiss();
    combo->performSubstitution(false, typed); // same code path as a normal expansion, erasing the typed word
    emit InputManager::instance().comboBreakerTyped();
}


//****************************************************************************************************************************************************
//
//****************************************************************************************************************************************************
void SuggestionPopup::placeAtCaret() {
    POINT pt = {};
    GUITHREADINFO gti = { sizeof(gti) };
    HWND const fg = GetForegroundWindow();
    if (fg && GetGUIThreadInfo(GetWindowThreadProcessId(fg, nullptr), &gti) && gti.hwndCaret &&
        (gti.rcCaret.bottom > gti.rcCaret.top)) {
        pt = { gti.rcCaret.left, gti.rcCaret.bottom };
        ClientToScreen(gti.hwndCaret, &pt);
    } else
        GetCursorPos(&pt); // ponytail: Chromium/Electron expose no caret, fall back to the mouse
    qreal const dpr = this->screen() ? this->screen()->devicePixelRatio() : 1.0;
    this->move(QPoint(qRound(pt.x / dpr), qRound(pt.y / dpr + 4)));
}


//****************************************************************************************************************************************************
/// Mouse clicks are "combo breakers" for the engine, but a click on the popup itself must not dismiss it.
//****************************************************************************************************************************************************
void SuggestionPopup::dismissUnlessHovered() {
    RECT r;
    POINT pt;
    if (this->isVisible() && GetCursorPos(&pt) && GetWindowRect(reinterpret_cast<HWND>(this->winId()), &r) && PtInRect(&r, pt))
        return;
    this->dismiss();
}
