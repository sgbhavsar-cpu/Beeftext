/// \file
/// \brief The last clipboard entries, kept in memory only.

#ifndef BEEFTEXT_CLIPBOARD_HISTORY_H
#define BEEFTEXT_CLIPBOARD_HISTORY_H


#include "Rich/RichContent.h"


/// \brief Put entry first, drop its older duplicate and everything beyond maxCount.
void addHistoryEntry(QList<std::shared_ptr<RichContent>> &entries, std::shared_ptr<RichContent> const &entry,
    qsizetype maxCount);
void startClipboardHistory(); ///< Record what gets copied from now on
void registerClipboardHistoryShortcut(); ///< Ctrl+Alt+Shift+H
void showClipboardHistory();


#endif // #ifndef BEEFTEXT_CLIPBOARD_HISTORY_H
