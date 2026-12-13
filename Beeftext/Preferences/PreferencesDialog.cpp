/// \file
/// \author Xavier Michelon
///
/// \brief Implementation of preferences dialog
///
/// Copyright (c) Xavier Michelon. All rights reserved.  
/// Licensed under the MIT License. See LICENSE file in the project root for full license information.  


#include "stdafx.h"
#include "PreferencesDialog.h"
#include "BeeftextGlobals.h"
#include "Panes/PrefPaneSuggestions.h"
#include <XMiLib/XMiLibConstants.h>


namespace {


QString const kExportFileName = "BeeftextPrefs.json"; ///< The default file name for export/import of preferences.


}


//****************************************************************************************************************************************************
/// \param[in] parent The parent widget of the dialog
//****************************************************************************************************************************************************
PreferencesDialog::PreferencesDialog(QWidget *parent)
    : QDialog(parent, xmilib::constants::kDefaultDialogFlags), prefs_(PreferencesManager::instance()) {
    ui_.setupUi(this);

    connect(ui_.buttonResetWarnings, &QPushButton::clicked, this, &PreferencesDialog::onResetWarnings);
    connect(ui_.buttonImport, &QPushButton::clicked, this, &PreferencesDialog::onImport);
    connect(ui_.buttonExport, &QPushButton::clicked, this, &PreferencesDialog::onExport);
    connect(ui_.buttonDefaults, &QPushButton::clicked, this, &PreferencesDialog::onResetToDefaultValues);
    connect(ui_.buttonClose, &QPushButton::clicked, this, &PreferencesDialog::onClose);

    // New "Suggestions" section, placed after the combo/expansion tab
    auto *suggestionsPane = new PrefPaneSuggestions(this);
    ui_.tabPreferences->insertTab(2, suggestionsPane, tr("Suggestions"));
    panes_ = { ui_.paneBehavior, ui_.paneCombos, suggestionsPane, ui_.paneEmojis, ui_.paneAppearance, ui_.paneAdvanced };
    this->load();
    ui_.tabPreferences->setCurrentIndex(0);
    this->setupSidebar();
    QSize const size = QDialog::sizeHint();
    this->setMinimumSize(size);
    this->resize(size);
}


//****************************************************************************************************************************************************
/// Replace the tab bar with a left sidebar plus a search box. Typing in the box hides the sections that contain no
/// matching label/checkbox/button text and highlights the matching widgets.
//****************************************************************************************************************************************************
void PreferencesDialog::setupSidebar() {
    QTabWidget *tabs = ui_.tabPreferences;
    static QStringList const titles = { tr("General"), tr("Expansion"), tr("Suggestions"), tr("Emoji"), tr("Appearance"),
        tr("Advanced") }; // ponytail: runtime titles, same order as the tabs
    for (qint32 i = 0; i < tabs->count() && i < titles.size(); ++i)
        tabs->setTabText(i, titles[i]);

    auto *search = new QLineEdit(this);
    search->setPlaceholderText(tr("Search settings..."));
    search->setClearButtonEnabled(true);
    auto *list = new QListWidget(this);
    list->setFixedWidth(170);
    list->setSpacing(2);
    for (qint32 i = 0; i < tabs->count(); ++i)
        list->addItem(tabs->tabText(i));
    list->setCurrentRow(0);
    tabs->tabBar()->hide();

    auto *left = new QVBoxLayout;
    left->addWidget(search);
    left->addWidget(list, 1);
    auto *row = new QHBoxLayout;
    ui_.verticalLayout->removeWidget(tabs);
    row->addLayout(left);
    row->addWidget(tabs, 1);
    ui_.verticalLayout->insertLayout(0, row);

    connect(list, &QListWidget::currentRowChanged, tabs, [tabs](int r) { if (r >= 0) tabs->setCurrentIndex(r); });
    connect(search, &QLineEdit::textChanged, this, [tabs, list](QString const &text) {
        QString const needle = text.trimmed();
        qint32 first = -1;
        for (qint32 i = 0; i < tabs->count(); ++i) {
            bool any = needle.isEmpty() || tabs->tabText(i).contains(needle, Qt::CaseInsensitive);
            for (QWidget *w: tabs->widget(i)->findChildren<QWidget *>()) {
                QString t;
                if (auto *b = qobject_cast<QAbstractButton *>(w)) t = b->text();
                else if (auto *l = qobject_cast<QLabel *>(w)) t = l->text();
                else continue;
                bool const hit = !needle.isEmpty() && t.contains(needle, Qt::CaseInsensitive);
                w->setStyleSheet(hit ? "background: #fff3a0; color: black;" : QString());
                any = any || hit;
            }
            list->item(i)->setHidden(!any);
            if (any && first < 0)
                first = i;
        }
        if (first >= 0 && list->item(list->currentRow())->isHidden())
            list->setCurrentRow(first);
    });
}


//****************************************************************************************************************************************************
// 
//****************************************************************************************************************************************************
void PreferencesDialog::load() const {
    for (PrefPane const *pane: panes_)
        pane->load();
}


//****************************************************************************************************************************************************
/// \return true if and only if the settings are consistent.
//****************************************************************************************************************************************************
bool PreferencesDialog::validateInput() {
    for (PrefPane *pane: panes_)
        if (!pane->validateInput())
            return false;
    return true;
}


//****************************************************************************************************************************************************
/// \param[in] event The event.
//****************************************************************************************************************************************************
void PreferencesDialog::changeEvent(QEvent *event) {
    if (QEvent::LanguageChange == event->type())
        ui_.retranslateUi(this);
    QDialog::changeEvent(event);
}


//****************************************************************************************************************************************************
// 
//****************************************************************************************************************************************************
void PreferencesDialog::onResetToDefaultValues() {
    if (QMessageBox::Yes != QMessageBox::question(this, tr("Reset Preferences"), tr("Are you sure you want to reset "
                                                                                    "the preferences to their default values?"), QMessageBox::Yes | QMessageBox::No, QMessageBox::No))
        return;

    previousComboListPath_ = prefs_.comboListFolderPath();
    prefs_.reset();
    this->load();
}


//****************************************************************************************************************************************************
//
//****************************************************************************************************************************************************
void PreferencesDialog::onResetWarnings() {
    if (QMessageBox::Yes == QMessageBox::question(this, tr("Reset Warnings"), tr("Are you sure you want to reset "
                                                                                 "all warnings?"), QMessageBox::Yes | QMessageBox::No, QMessageBox::No))
        prefs_.resetWarnings();
}


//****************************************************************************************************************************************************
// 
//****************************************************************************************************************************************************
void PreferencesDialog::onClose() {
    if (this->validateInput())
        this->close();
}


//****************************************************************************************************************************************************
//
//****************************************************************************************************************************************************
void PreferencesDialog::onExport() {
    QString const path = QFileDialog::getSaveFileName(this, tr("Export Preferences"), QDir(QStandardPaths::writableLocation(QStandardPaths::DesktopLocation)).absoluteFilePath(kExportFileName), globals::jsonFileDialogFilter());
    if (path.isEmpty())
        return;
    if (!prefs_.save(path))
        QMessageBox::critical(this, tr("Error"), tr("An error occurred while exporting the preferences."));
}


//****************************************************************************************************************************************************
//
//****************************************************************************************************************************************************
void PreferencesDialog::onImport() {
    QString const path = QFileDialog::getOpenFileName(this, tr("Import Preferences"), QDir(QStandardPaths::writableLocation(QStandardPaths::DesktopLocation)).absoluteFilePath(kExportFileName), globals::jsonFileDialogFilter());
    if (path.isEmpty())
        return;
    if (!prefs_.load(path))
        QMessageBox::critical(this, tr("Error"), tr("An error occurred while importing the preferences."));
    this->load();
}
