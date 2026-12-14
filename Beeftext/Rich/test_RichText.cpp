/// \file
/// \brief Self-check of RichText.h. Not part of the application. From a Visual Studio command prompt, with Qt in %QT%:
/// cl /std:c++20 /Zc:__cplusplus /permissive- /EHsc /MD /utf-8 /I%QT%\include /I%QT%\include\QtCore test_RichText.cpp %QT%\lib\Qt6Core.lib

#include "RichText.h"
#include <cstdio>
#include <cstdlib>

#define CHECK(c) do { if (!(c)) { std::printf("FAILED line %d: %s\n", __LINE__, #c); std::exit(1); } } while (0)

int main() {
    using namespace richtext;
    QStringList seen;
    auto const resolve = [&](QString const &v) { seen << v; return QString("<A&B>\r\nx"); };

    // plain variable
    CHECK(replaceHtmlVariables("<p>Hi #{input:Name}!</p>", resolve) == "<p>Hi &lt;A&amp;B&gt;<br>x!</p>");
    CHECK(seen.last() == "input:Name");
    // split by Word, with an entity and a wrapped line
    QString const out = replaceHtmlVariables("#<span>{input:Order</span>\r\nnumber&nbsp;2}.", resolve);
    CHECK(seen.last() == "input:Order number 2");
    CHECK(out == "&lt;A&amp;B&gt;<br>x<span></span>.");
    // CSS and lone braces are left alone
    CHECK(replaceHtmlVariables("#id {a:b} {c}", resolve) == "#id {a:b} {c}");

    // header offsets are byte positions, with non-ASCII text
    QString const html = QString::fromUtf8("<html><!--StartFragment-->h\xc3\xa9llo<!--EndFragment--></html>");
    QByteArray const data = buildCfHtml(html);
    CHECK(cfHtmlBody(data) == html);
    qint64 const s = cfHtmlField(data, "StartFragment"), e = cfHtmlField(data, "EndFragment");
    CHECK(data.mid(s, e - s) == QByteArray("h\xc3\xa9llo"));

    CHECK(isSafeRelativePath("files/0/a.pdf") && !isSafeRelativePath("../x") && !isSafeRelativePath("a/../../x"));
    CHECK(!isSafeRelativePath("C:/x") && !isSafeRelativePath("\\\\server\\x") && !isSafeRelativePath("/x"));
    std::puts("all checks passed");
    return 0;
}
