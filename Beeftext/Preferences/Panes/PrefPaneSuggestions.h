/// \file
/// \brief Preference pane for the autocomplete suggestion popup (built in code, no .ui).


#ifndef BEEFTEXT_PREF_PANE_SUGGESTIONS_H
#define BEEFTEXT_PREF_PANE_SUGGESTIONS_H


#include "PrefPane.h"
#include "Preferences/PreferencesManager.h"


class PrefPaneSuggestions : public PrefPane {
Q_OBJECT
public:
    explicit PrefPaneSuggestions(QWidget *parent = nullptr)
        : PrefPane(parent), prefs_(PreferencesManager::instance()) {
        checkEnabled_ = new QCheckBox(tr("Show autocomplete suggestions while typing"), this);
        spinMin_ = new QSpinBox(this);
        spinMin_->setRange(2, 10);
        spinMax_ = new QSpinBox(this);
        spinMax_->setRange(3, 15);
        auto *form = new QFormLayout(this);
        form->addRow(checkEnabled_);
        form->addRow(tr("Start suggesting after (letters)"), spinMin_);
        form->addRow(tr("Maximum suggestions shown"), spinMax_);
        form->addRow(new QLabel(tr("Tab / Enter accepts, Up / Down navigate, Esc dismisses. Limit suggestions to "
                                   "applications per group in the group's settings."), this));
        connect(checkEnabled_, &QCheckBox::toggled, this, [this](bool b) { prefs_.setSuggestionsEnabled(b); });
        connect(spinMin_, &QSpinBox::valueChanged, this, [this](int v) { prefs_.setSuggestionMinChars(v); });
        connect(spinMax_, &QSpinBox::valueChanged, this, [this](int v) { prefs_.setSuggestionMaxItems(v); });
    }

    void load() const override {
        QSignalBlocker b1(checkEnabled_), b2(spinMin_), b3(spinMax_);
        checkEnabled_->setChecked(prefs_.suggestionsEnabled());
        spinMin_->setValue(prefs_.suggestionMinChars());
        spinMax_->setValue(prefs_.suggestionMaxItems());
    }

private:
    PreferencesManager &prefs_;
    QCheckBox *checkEnabled_;
    QSpinBox *spinMin_, *spinMax_;
};


#endif // #ifndef BEEFTEXT_PREF_PANE_SUGGESTIONS_H
