/// \file
/// \brief Implementation of the clipboard history and its window.

#include "stdafx.h"
#include "ClipboardHistory.h"
#include "BeeftextUtils.h"
#include "BeeftextGlobals.h"
#include "InputManager.h"
#include "KeyboardMapper.h"
#include "Picker/PickerWindow.h"
#include "Preferences/PreferencesManager.h"
#include <XMiLib/GlobalShortcut/GlobalShortcutManager.h>


namespace {


using SpEntry = std::shared_ptr<RichContent>;
QList<SpEntry> history; ///< Newest first. Never written to disk.
qint64 constexpr kMaxEntrySize = 20 * 1024 * 1024; ///< ponytail: bigger copies are not recorded


//**********************************************************************************************************************
//
//**********************************************************************************************************************
QMap<QString, QByteArray> contentOf(RichContent const &entry) {
    QMap<QString, QByteArray> result;
    for (RichContent::Format const &f: entry.formats)
        result.insert(f.name, entry.bytes(f.file));
    return result;
}


//**********************************************************************************************************************
/// \return The plain text of the entry, or a placeholder if it has none.
//**********************************************************************************************************************
QString textOf(RichContent const &entry) {
    QByteArray const data = contentOf(entry).value(QString("#%1").arg(CF_UNICODETEXT));
    if (data.isEmpty())
        return entry.placeholderText();
    auto const *chars = reinterpret_cast<char16_t const *>(data.constData());
    qsizetype length = 0;
    while (length < data.size() / 2 && chars[length])
        ++length;
    return QString::fromUtf16(chars, length);
}


//**********************************************************************************************************************
//
//**********************************************************************************************************************
void pasteEntry(SpEntry const &entry) {
    InputManager &inputManager = InputManager::instance();
    bool const wasKeyboardHookEnabled = inputManager.setKeyboardHookEnabled(false);
    QString error;
    if (entry->isRich() && shouldPasteRich(*entry, getActiveExecutableFileName())) {
        if (!pasteRich(*entry, nullptr, nullptr, &error))
            QTimer::singleShot(0, qApp, [error] { QMessageBox::warning(nullptr, QObject::tr("Beeftext"), error); });
    } else
        insertText(textOf(*entry).replace("\r\n", "\n"));
    inputManager.setKeyboardHookEnabled(wasKeyboardHookEnabled);
}


//**********************************************************************************************************************
//
//**********************************************************************************************************************
class HistoryWindow : public QDialog {
public:
    explicit HistoryWindow(HWND target)
        : target_(target) {
        this->setWindowTitle(QObject::tr("Clipboard History"));
        this->setAttribute(Qt::WA_DeleteOnClose);
        this->setWindowFlag(Qt::WindowStaysOnTopHint);
        this->resize(520, 420);
        auto *layout = new QVBoxLayout(this);
        search_ = new QLineEdit(this);
        search_->setPlaceholderText(QObject::tr("Search"));
        search_->installEventFilter(this);
        layout->addWidget(search_);
        list_ = new QListWidget(this);
        list_->setIconSize(QSize(64, 40));
        layout->addWidget(list_);
        auto *buttons = new QHBoxLayout();
        layout->addLayout(buttons);
        auto const button = [&](QString const &label, auto const &action) {
            auto *b = new QPushButton(label, this);
            b->setAutoDefault(false);
            buttons->addWidget(b);
            QObject::connect(b, &QPushButton::clicked, this, action);
        };
        button(QObject::tr("Paste (Enter)"), [this] { this->paste(); });
        button(QObject::tr("Save as Combo (Ctrl+S)"), [this] { this->saveAsCombo(); });
        button(QObject::tr("Delete (Shift+Del)"), [this] { this->removeCurrent(); });
        button(QObject::tr("Clear All"), [this] { history.clear(); this->fill(); });
        QObject::connect(search_, &QLineEdit::textChanged, this, [this] { this->fill(); });
        QObject::connect(list_, &QListWidget::itemDoubleClicked, this, [this] { this->paste(); });
        this->fill();
        search_->setFocus();
    }

protected:
    bool eventFilter(QObject *object, QEvent *event) override {
        if (event->type() == QEvent::KeyPress) {
            auto const *key = static_cast<QKeyEvent *>(event);
            bool const ctrl = key->modifiers().testFlag(Qt::ControlModifier);
            bool const shift = key->modifiers().testFlag(Qt::ShiftModifier);
            switch (key->key()) {
            case Qt::Key_Up:
                list_->setCurrentRow(qMax(0, list_->currentRow() - 1));
                return true;
            case Qt::Key_Down:
                list_->setCurrentRow(qMin(list_->count() - 1, list_->currentRow() + 1));
                return true;
            case Qt::Key_Return:
            case Qt::Key_Enter:
                this->paste();
                return true;
            case Qt::Key_S:
                if (!ctrl)
                    break;
                this->saveAsCombo();
                return true;
            case Qt::Key_Delete:
                if (!shift)
                    break;
                this->removeCurrent();
                return true;
            default:
                break;
            }
        }
        return QDialog::eventFilter(object, event);
    }

private:
    void fill() {
        list_->clear();
        for (qsizetype i = 0; i < history.size(); ++i) {
            SpEntry const &entry = history[i];
            QString const text = textOf(*entry);
            if (!text.contains(search_->text(), Qt::CaseInsensitive))
                continue;
            QString label = text.left(200).simplified();
            if (entry->isRich())
                label = entry->marker() + " " + label;
            auto *item = new QListWidgetItem(label, list_);
            item->setData(Qt::UserRole, i);
            if (entry->hasImage() && !entry->hasText())
                item->setIcon(QPixmap::fromImage(entry->thumbnail()));
        }
        list_->setCurrentRow(0);
    }

    qsizetype currentIndex() const {
        QListWidgetItem const *item = list_->currentItem();
        qsizetype const i = item ? item->data(Qt::UserRole).toLongLong() : -1;
        return i < history.size() ? i : -1; // the history may have been trimmed meanwhile
    }

    void paste() {
        qsizetype const i = this->currentIndex();
        if (i < 0)
            return;
        SpEntry const entry = history[i];
        HWND const target = target_;
        this->close();
        SetForegroundWindow(target);
        QTimer::singleShot(150, qApp, [entry] { pasteEntry(entry); }); // leave the application time to get focus
    }

    void saveAsCombo() {
        qsizetype const i = this->currentIndex();
        if (i < 0)
            return;
        SpEntry const entry = history[i];
        this->close();
        // a copy: saving the combo moves the data out of memory
        QTimer::singleShot(0, qApp, [entry] {
            newComboWithSnippet(textOf(*entry), entry->isRich() ? std::make_shared<RichContent>(*entry) : nullptr);
        });
    }

    void removeCurrent() {
        qsizetype const i = this->currentIndex();
        if (i < 0)
            return;
        qint32 const row = list_->currentRow();
        history.removeAt(i);
        this->fill();
        list_->setCurrentRow(qMin(row, list_->count() - 1));
    }

    HWND target_;
    QLineEdit *search_ { nullptr };
    QListWidget *list_ { nullptr };
};


} // namespace


//**********************************************************************************************************************
//
//**********************************************************************************************************************
void addHistoryEntry(QList<std::shared_ptr<RichContent>> &entries, std::shared_ptr<RichContent> const &entry,
    qsizetype maxCount) {
    if (entry) {
        QMap<QString, QByteArray> const content = contentOf(*entry);
        entries.removeIf([&](SpEntry const &other) { return contentOf(*other) == content; });
        entries.prepend(entry);
    }
    while (entries.size() > qMax<qsizetype>(0, maxCount))
        entries.removeLast();
}


//**********************************************************************************************************************
//
//**********************************************************************************************************************
void startClipboardHistory() {
    auto *timer = new QTimer(qApp); // applications often fill the clipboard in several steps
    timer->setSingleShot(true);
    timer->setInterval(200);
    QObject::connect(QGuiApplication::clipboard(), &QClipboard::dataChanged, timer,
        qOverload<>(&QTimer::start));
    QObject::connect(timer, &QTimer::timeout, qApp, [] {
        PreferencesManager const &prefs = PreferencesManager::instance();
        qint32 const maxCount = prefs.clipboardHistorySize();
        if (!prefs.beeftextEnabled())
            return;
        SpEntry entry = maxCount > 0 ? RichContent::captureFromClipboard(true) : nullptr;
        if (entry && entry->totalSize() > kMaxEntrySize)
            entry.reset();
        addHistoryEntry(history, entry, maxCount);
    });
}


//**********************************************************************************************************************
//
//**********************************************************************************************************************
void showClipboardHistory() {
    static QPointer<HistoryWindow> window;
    if (!window) {
        addHistoryEntry(history, nullptr, PreferencesManager::instance().clipboardHistorySize());
        window = new HistoryWindow(GetForegroundWindow());
    }
    window->show();
    window->raise();
    window->activateWindow();
    SetForegroundWindow(reinterpret_cast<HWND>(window->winId()));
}


//**********************************************************************************************************************
/// \note ponytail: fixed to Ctrl+Alt+Shift+H, add a preference if it clashes with something.
//**********************************************************************************************************************
void registerClipboardHistoryShortcut() {
    KeyboardMapper &mapper = KeyboardMapper::instance();
    xmilib::GlobalShortcut const *sc = xmilib::GlobalShortcutManager::instance().create(
        mapper.qtModifiersToNativeModifiers(Qt::ControlModifier | Qt::AltModifier | Qt::ShiftModifier),
        mapper.qtKeyToVirtualKeyCode(Qt::Key_H));
    if (sc)
        QObject::connect(sc, &xmilib::GlobalShortcut::triggered, &showClipboardHistory);
    else
        globals::debugLog().addWarning("The clipboard history shortcut (Ctrl+Alt+Shift+H) could not be registered.");
}
