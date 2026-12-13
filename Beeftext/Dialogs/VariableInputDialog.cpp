/// \file
/// \author 
///
/// \brief Implementation of dialog class for interactively providing the value of a variable
///  
/// Copyright (c) . All rights reserved.  
/// Licensed under the MIT License. See LICENSE file in the project root for full license information. 


#include "stdafx.h"
#include "VariableInputDialog.h"
#include "Suggest/SuggestionPopup.h"
#include <XMiLib/XMiLibConstants.h>


//****************************************************************************************************************************************************
/// \brief Resolve \\ \} \, \= and \| .
//****************************************************************************************************************************************************
static QString unescape(QString str) {
    static QRegularExpression const escapeRx(R"(\\([\\,}=|]))");
    return str.replace(escapeRx, R"(\1)");
}


//****************************************************************************************************************************************************
/// \param[in] description The field description.
/// \return The part before the first unescaped '=' for a text field, the whole description for a drop-down.
//****************************************************************************************************************************************************
QString VariableInputDialog::fieldName(QString const &description) {
    static QRegularExpression const equalRx(R"((?<!\\)=)");
    qsizetype const index = description.startsWith("choice:") ? -1 : description.indexOf(equalRx);
    return index < 0 ? description : description.left(index);
}


//****************************************************************************************************************************************************
/// \param[in] descriptions The description of each field.
//****************************************************************************************************************************************************
VariableInputDialog::VariableInputDialog(QStringList const &descriptions)
    : QDialog(nullptr, xmilib::constants::kDefaultDialogFlags) {
    auto *layout = new QVBoxLayout(this);
    for (QString const &description: descriptions) {
        if (description.startsWith("choice:")) {
            auto *box = new QComboBox(this);
            QString items = description.mid(7);
            static QRegularExpression const pipeRx(R"((?<!\\)\|)");
            qsizetype const pipe = items.indexOf(pipeRx);
            if (pipe >= 0) {
                layout->addWidget(new QLabel(unescape(items.left(pipe)), this));
                items = items.mid(pipe + 1);
            }
            // split on commas that are not escaped
            static QRegularExpression const itemRx(R"((?:\\.|[^,\\])+)");
            QRegularExpressionMatchIterator it = itemRx.globalMatch(items);
            while (it.hasNext())
                box->addItem(unescape(it.next().captured(0)));
            edits_.append(box);
        } else {
            QString const name = fieldName(description);
            layout->addWidget(new QLabel(unescape(name), this));
            auto *edit = new QLineEdit(this);
            edit->setText(unescape(description.mid(name.size() + 1))); // empty when there is no default
            edit->selectAll(); // typing replaces the default
            edits_.append(edit);
        }
        layout->addWidget(edits_.back());
    }
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);
    this->setMinimumWidth(320);
    if (!edits_.isEmpty())
        edits_.front()->setFocus();
}


//****************************************************************************************************************************************************
/// \param[in] event The event.
//****************************************************************************************************************************************************
void VariableInputDialog::showEvent(QShowEvent *event) {
    this->raise();
    this->activateWindow();
    QDialog::showEvent(event);
}


//****************************************************************************************************************************************************
/// \param[in] descriptions The description of each field.
/// \param[in,out] outValues The user input is added to this map, keyed by description.
/// \return false if the user cancelled.
//****************************************************************************************************************************************************
bool VariableInputDialog::run(QStringList const &descriptions, QMap<QString, QString> &outValues) {
    SuggestionPopup::instance().dismiss(); // it would steal Tab and Enter from the form
    VariableInputDialog dlg(descriptions);
    if (Accepted != dlg.exec())
        return false;
    for (qsizetype i = 0; i < descriptions.size(); ++i)
    {
        auto const *box = qobject_cast<QComboBox const *>(dlg.edits_[i]);
        outValues.insert(fieldName(descriptions[i]), box ? box->currentText()
            : static_cast<QLineEdit const *>(dlg.edits_[i])->text());
    }
    return true;
}


//****************************************************************************************************************************************************
/// \param[in] event The event
//****************************************************************************************************************************************************
void VariableInputDialog::changeEvent(QEvent *event) {
    if ((event->type() == QEvent::ActivationChange) && !this->isActiveWindow())
        this->reject(); // when the dialog looses the focus, we dismiss is because we don't know where the input
    // focus can be now.
    QWidget::changeEvent(event);
}
