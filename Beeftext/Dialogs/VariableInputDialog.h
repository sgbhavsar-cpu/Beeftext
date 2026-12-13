/// \file
/// \author 
///
/// \brief Declaration of dialog class for interactively providing the value of a variable
///  
/// Copyright (c) . All rights reserved.  
/// Licensed under the MIT License. See LICENSE file in the project root for full license information. 


#ifndef BEEFTEXT_VARIABLE_INPUT_DIALOG_H
#define BEEFTEXT_VARIABLE_INPUT_DIALOG_H


//****************************************************************************************************************************************************
/// \brief A dialog class for interactively providing the value of a variable
//****************************************************************************************************************************************************
class VariableInputDialog : public QDialog {
Q_OBJECT
public: // member functions
    explicit VariableInputDialog(QStringList const &descriptions); ///< Default constructor
    VariableInputDialog(VariableInputDialog const &) = delete; ///< Disabled copy-constructor
    VariableInputDialog(VariableInputDialog &&) = delete; ///< Disabled assignment copy-constructor
    ~VariableInputDialog() override = default; ///< Destructor
    VariableInputDialog &operator=(VariableInputDialog const &) = delete; ///< Disabled assignment operator
    VariableInputDialog &operator=(VariableInputDialog &&) = delete; ///< Disabled move assignment operator

protected: // member function
    void showEvent(QShowEvent *event) override; ///< Callback for the show event

public: // static member functions
    /// \brief Ask for all the values in one form. Values are added to outValues, keyed by description.
    /// A text field is "Name" or "Name=default", a drop-down is "choice:a,b" or "choice:Label|a,b".
    static bool run(QStringList const &descriptions, QMap<QString, QString> &outValues);
    static QString fieldName(QString const &description); ///< The key under which the value of a field is stored

protected: // member functions
    void changeEvent(QEvent *) override; ///< Change event handler

private: // data members
    QList<QWidget *> edits_; ///< QLineEdit or QComboBox, one per description, same order
};


#endif // #ifndef BEEFTEXT_VARIABLE_INPUT_DIALOG_H
