/// \file
/// \author Xavier Michelon
///
/// \brief Declaration of functions related to combo variables


#ifndef BEEFTEXT_COMBO_VARIABLE_H
#define BEEFTEXT_COMBO_VARIABLE_H


/// \brief Ask for all the #{input:} values of a snippet in a single form.
void askInputVariables(QString const &snippet, QMap<QString, QString> &knownInputVariables, bool &outCancelled);


//****************************************************************************************************************************************************
//
//****************************************************************************************************************************************************
QString evaluateVariable(QString const &variable, QSet<QString> const &forbiddenSubCombos,
    QMap<QString, QString> &knownInputVariables, bool &outCancelled); ///< Compute the value of a variable.


#endif // #ifndef BEEFTEXT_COMBO_VARIABLE_H
