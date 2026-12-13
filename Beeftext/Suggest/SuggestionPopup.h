/// \file
/// \brief Autocomplete-style suggestion popup shown while typing a combo keyword.


#ifndef BEEFTEXT_SUGGESTION_POPUP_H
#define BEEFTEXT_SUGGESTION_POPUP_H


#include "Combo/Combo.h"


//****************************************************************************************************************************************************
/// \brief Non-focus-stealing list of combos matching the word being typed (VS Code-like: prefix, contains, fuzzy).
//****************************************************************************************************************************************************
class SuggestionPopup : public QListWidget {
Q_OBJECT
public: // static functions
    static SuggestionPopup &instance(); ///< The only instance

public: // member functions
    void suggest(QString const &word); ///< Recompute suggestions for the typed word, show or hide accordingly
    void dismiss(); ///< Hide and forget suggestions
    void dismissUnlessHovered(); ///< Dismiss, except when the mouse is over the popup (a click on it must reach us)
    bool isActive() const; ///< Is the popup showing suggestions
    bool handleKey(quint32 vk); ///< Handle a navigation key. Returns true if the key was consumed.

private: // member functions
    SuggestionPopup();
    void accept(); ///< Insert the selected combo in place of the typed word
    void placeAtCaret(); ///< Position the popup under the text caret

private: // data members
    QString word_; ///< The word being completed
    QList<SpCombo> combos_; ///< Combos matching the entries, in display order
};


#endif // #ifndef BEEFTEXT_SUGGESTION_POPUP_H
