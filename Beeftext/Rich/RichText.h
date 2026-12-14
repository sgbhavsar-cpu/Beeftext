/// \file
/// \brief Pure text functions for rich snippets (QtCore only, checked by test_RichText.cpp).

#ifndef BEEFTEXT_RICH_TEXT_H
#define BEEFTEXT_RICH_TEXT_H

#include <QtCore>
#include <functional>


namespace richtext {


//**********************************************************************************************************************
/// \brief Decode the HTML entities that can appear inside a variable typed in Word or a browser.
//**********************************************************************************************************************
inline QString decodeEntities(QString const &str) {
    static QRegularExpression const rx(R"(&(#x[0-9a-fA-F]+|#\d+|nbsp|lt|gt|quot|apos|amp);)");
    QString result;
    qsizetype last = 0;
    for (QRegularExpressionMatchIterator it = rx.globalMatch(str); it.hasNext();) {
        QRegularExpressionMatch const m = it.next();
        result += str.mid(last, m.capturedStart() - last);
        QString const e = m.captured(1);
        if (e == "nbsp") result += ' ';
        else if (e == "lt") result += '<';
        else if (e == "gt") result += '>';
        else if (e == "quot") result += '"';
        else if (e == "apos") result += '\'';
        else if (e == "amp") result += '&';
        else {
            uint const code = e.startsWith("#x") ? e.mid(2).toUInt(nullptr, 16) : e.mid(1).toUInt();
            char32_t const c = code;
            result += QString::fromUcs4(&c, 1);
        }
        last = m.capturedEnd();
    }
    return result + str.mid(last);
}


//**********************************************************************************************************************
/// \brief Replace the #{...} variables of an HTML document. Word often splits a variable with tags (spell checker,
/// formatting): the tags are removed from the variable name and put back after the value, so the HTML stays balanced.
///
/// \param[in] html The HTML.
/// \param[in] resolve Returns the plain text value of a variable (name without #{}).
//**********************************************************************************************************************
inline QString replaceHtmlVariables(QString const &html, std::function<QString(QString const &)> const &resolve) {
    static QRegularExpression const rx(R"(#(?:<[^>]*>)*\{((?:<[^>]*>|\\.|[^<{}\\])*)\})");
    static QRegularExpression const tagRx(R"(<[^>]*>)");
    static QRegularExpression const newLineRx(R"(\s*[\r\n]+\s*)");
    QString result;
    qsizetype last = 0;
    for (QRegularExpressionMatchIterator it = rx.globalMatch(html); it.hasNext();) {
        QRegularExpressionMatch const m = it.next();
        result += html.mid(last, m.capturedStart() - last);
        QString tags;
        for (QRegularExpressionMatchIterator t = tagRx.globalMatch(m.captured(0)); t.hasNext();)
            tags += t.next().captured(0);
        QString name = m.captured(1);
        name.remove(tagRx).replace(newLineRx, " ");
        name = decodeEntities(name).replace(QChar(0xa0), ' ');
        QString value = resolve(name).toHtmlEscaped();
        value.remove('\r').replace('\n', "<br>");
        result += value + tags;
        last = m.capturedEnd();
    }
    return result + html.mid(last);
}


//**********************************************************************************************************************
/// \return The value of a numeric field of the header of the clipboard 'HTML Format', -1 if absent.
//**********************************************************************************************************************
inline qint64 cfHtmlField(QByteArray const &data, char const *name) {
    QRegularExpression const rx(QString("%1:(-?\\d+)").arg(name));
    QRegularExpressionMatch const m = rx.match(QString::fromLatin1(data.left(1024)));
    return m.hasMatch() ? m.captured(1).toLongLong() : -1;
}


//**********************************************************************************************************************
/// \return The HTML part of the clipboard 'HTML Format' data.
//**********************************************************************************************************************
inline QString cfHtmlBody(QByteArray const &data) {
    qint64 start = cfHtmlField(data, "StartHTML"), end = cfHtmlField(data, "EndHTML");
    if (start < 0 || end < 0) {
        start = cfHtmlField(data, "StartFragment");
        end = cfHtmlField(data, "EndFragment");
    }
    if (start < 0 || end < start || start >= data.size())
        return QString();
    return QString::fromUtf8(data.mid(start, end - start));
}


//**********************************************************************************************************************
/// \brief Build clipboard 'HTML Format' data. The offsets of the header are byte positions in the UTF-8 data.
//**********************************************************************************************************************
inline QByteArray buildCfHtml(QString const &html) {
    QByteArray const body = html.toUtf8();
    QByteArray const startMarker = "<!--StartFragment-->", endMarker = "<!--EndFragment-->";
    qsizetype fragStart = body.indexOf(startMarker);
    fragStart = fragStart < 0 ? 0 : fragStart + startMarker.size();
    qsizetype fragEnd = body.indexOf(endMarker);
    if (fragEnd < 0)
        fragEnd = body.size();
    QString const header = "Version:0.9\r\nStartHTML:%1\r\nEndHTML:%2\r\nStartFragment:%3\r\nEndFragment:%4\r\n";
    auto const number = [](qsizetype n) { return QString("%1").arg(n, 10, 10, QChar('0')); };
    qsizetype const h = header.arg(number(0), number(0), number(0), number(0)).size();
    return header.arg(number(h), number(h + body.size()), number(h + fragStart), number(h + fragEnd)).toLatin1()
           + body + '\0';
}


//**********************************************************************************************************************
/// \return true if the path is relative and stays inside its base folder. Used on paths read from imported archives.
//**********************************************************************************************************************
inline bool isSafeRelativePath(QString const &path) {
    if (path.isEmpty() || path.contains(':') || path.startsWith('/') || path.startsWith('\\'))
        return false;
    for (QString const &part: path.split(QRegularExpression(R"([/\\])")))
        if (part == ".." || part.isEmpty())
            return false;
    return true;
}


} // namespace richtext


#endif // #ifndef BEEFTEXT_RICH_TEXT_H
