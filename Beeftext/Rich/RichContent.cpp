/// \file
/// \brief Implementation of rich snippet content.

#include "stdafx.h"
#include "RichContent.h"
#include "RichText.h"
#include "BeeftextUtils.h"
#include "BeeftextGlobals.h"
#include "Shortcut.h"
#include "Clipboard/ClipboardManager.h"
#include "Preferences/PreferencesManager.h"
#include <shlobj.h>


namespace {


QString const kHtml = "HTML Format";
QString const kRtf = "Rich Text Format";
QString const kPng = "PNG";


//**********************************************************************************************************************
//
//**********************************************************************************************************************
QString stdName(UINT id) {
    return QString("#%1").arg(id);
}


//**********************************************************************************************************************
//
//**********************************************************************************************************************
QString formatName(UINT id) {
    if (id < 0xC000)
        return stdName(id);
    wchar_t buffer[256];
    int const length = GetClipboardFormatNameW(id, buffer, 256);
    return length > 0 ? QString::fromWCharArray(buffer, length) : QString();
}


//**********************************************************************************************************************
//
//**********************************************************************************************************************
UINT formatId(QString const &name) {
    if (name.startsWith('#'))
        return name.mid(1).toUInt();
    return RegisterClipboardFormatW(reinterpret_cast<LPCWSTR>(name.utf16()));
}


//**********************************************************************************************************************
/// \return false for formats that cannot be stored as bytes: GDI handles, synthesized ones, pointers into the source.
//**********************************************************************************************************************
bool canCapture(UINT id, QString const &name) {
    if (name.isEmpty())
        return false;
    switch (id) {
    case CF_TEXT: case CF_OEMTEXT: case CF_LOCALE: case CF_DIBV5: // synthesized by Windows from the others
    case CF_BITMAP: case CF_METAFILEPICT: case CF_PALETTE: case CF_ENHMETAFILE: case CF_OWNERDISPLAY:
        return false;
    default:
        break;
    }
    if ((id >= 0x80 && id <= 0x8E) || (id >= CF_PRIVATEFIRST && id <= CF_GDIOBJLAST))
        return false;
    return name != "DataObject" && name != "Ole Private Data" && !name.startsWith("ExcludeClipboard");
}


//**********************************************************************************************************************
//
//**********************************************************************************************************************
bool isFixedFormat(QString const &name) {
    return name == stdName(CF_UNICODETEXT) || name == stdName(CF_DIB) || name == stdName(CF_HDROP) || name == kHtml
           || name == kRtf || name == kPng;
}


//**********************************************************************************************************************
//
//**********************************************************************************************************************
QStringList pathsFromDrop(QByteArray const &data) {
    QStringList result;
    if (data.size() < qsizetype(sizeof(DROPFILES)))
        return result;
    DROPFILES header;
    memcpy(&header, data.constData(), sizeof(header));
    if (!header.fWide || header.pFiles >= DWORD(data.size()))
        return result;
    auto const *p = reinterpret_cast<char16_t const *>(data.constData() + header.pFiles);
    auto const *end = p + (data.size() - header.pFiles) / 2;
    while (p < end && *p) {
        char16_t const *start = p;
        while (p < end && *p)
            ++p;
        result << QString::fromUtf16(start, p - start);
        ++p;
    }
    return result;
}


//**********************************************************************************************************************
//
//**********************************************************************************************************************
QByteArray dropFromPaths(QStringList const &paths) {
    DROPFILES header = {};
    header.pFiles = sizeof(DROPFILES);
    header.fWide = TRUE;
    QByteArray result(reinterpret_cast<char const *>(&header), sizeof(header));
    for (QString const &path: paths) {
        QString const native = QDir::toNativeSeparators(path);
        result.append(reinterpret_cast<char const *>(native.utf16()), (native.size() + 1) * 2);
    }
    result.append(2, '\0');
    return result;
}


//**********************************************************************************************************************
/// \brief Recursively list the files of a path, as (source, relative destination).
//**********************************************************************************************************************
void listFiles(QString const &source, QString const &relative, QList<QPair<QString, QString>> &out) {
    QFileInfo const info(source);
    if (info.isDir()) {
        for (QString const &name: QDir(source).entryList(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot))
            listFiles(source + "/" + name, relative + "/" + name, out);
    } else if (info.isFile())
        out.append({ source, relative });
}


//**********************************************************************************************************************
//
//**********************************************************************************************************************
bool setClipboardBytes(UINT id, QByteArray const &data) {
    HGLOBAL const handle = GlobalAlloc(GMEM_MOVEABLE, qMax<qsizetype>(1, data.size()));
    if (!handle)
        return false;
    if (void *const p = GlobalLock(handle)) {
        memcpy(p, data.constData(), data.size());
        GlobalUnlock(handle);
        if (SetClipboardData(id, handle))
            return true; // the clipboard now owns the handle
    }
    GlobalFree(handle);
    return false;
}


//**********************************************************************************************************************
/// \return true if the clipboard could be opened. Another application may hold it for a moment.
//**********************************************************************************************************************
bool openClipboardWithRetry() {
    for (int attempt = 0; attempt < 10; ++attempt) {
        if (OpenClipboard(nullptr))
            return true;
        Sleep(20);
    }
    return false;
}


//**********************************************************************************************************************
/// \return true if the source asked for this clipboard content not to be recorded. The clipboard must be open.
//**********************************************************************************************************************
bool isMarkedPrivate() {
    for (wchar_t const *name: { L"ExcludeClipboardContentFromMonitorProcessing", L"Clipboard Viewer Ignore" })
        if (IsClipboardFormatAvailable(RegisterClipboardFormatW(name)))
            return true;
    HANDLE const handle = GetClipboardData(RegisterClipboardFormatW(L"CanIncludeInClipboardHistory"));
    if (!handle || GlobalSize(handle) < sizeof(DWORD))
        return false;
    auto const *value = static_cast<DWORD const *>(GlobalLock(handle));
    bool const result = value && *value == 0;
    GlobalUnlock(handle);
    return result;
}


} // namespace


//**********************************************************************************************************************
//
//**********************************************************************************************************************
std::shared_ptr<RichContent> RichContent::captureFromClipboard(bool forHistory) {
    auto result = std::make_shared<RichContent>();
    if (!openClipboardWithRetry())
        return nullptr;
    if (forHistory && isMarkedPrivate()) {
        CloseClipboard();
        return nullptr;
    }
    for (UINT id = EnumClipboardFormats(0); id; id = EnumClipboardFormats(id)) {
        QString const name = formatName(id);
        if (!canCapture(id, name) || (forHistory && !isFixedFormat(name)))
            continue;
        HANDLE const handle = GetClipboardData(id);
        if (!handle)
            continue;
        SIZE_T const size = GlobalSize(handle);
        void const *const p = size ? GlobalLock(handle) : nullptr;
        if (!p)
            continue;
        QString const file = QString("%1.bin").arg(result->formats.size());
        result->blobs.insert(file, QByteArray(static_cast<char const *>(p), qsizetype(size)));
        GlobalUnlock(handle);
        result->formats.append({ name, file });
    }
    CloseClipboard();
    for (Format const &f: result->formats)
        if (f.name == stdName(CF_HDROP))
            result->files = pathsFromDrop(result->blobs.value(f.file));
    return result->isRich() || (forHistory && result->hasText()) ? result : nullptr;
}


//**********************************************************************************************************************
//
//**********************************************************************************************************************
bool RichContent::isRich() const {
    return !files.isEmpty() || this->hasImage() || this->hasFormat(kHtml) || this->hasFormat(kRtf);
}


//**********************************************************************************************************************
//
//**********************************************************************************************************************
std::shared_ptr<RichContent> RichContent::fromJson(QJsonObject const &object) {
    auto result = std::make_shared<RichContent>();
    for (QJsonValue const &v: object["formats"].toArray()) {
        QString const file = v.toObject()["file"].toString();
        if (richtext::isSafeRelativePath(file))
            result->formats.append({ v.toObject()["name"].toString(), file });
    }
    for (QJsonValue const &v: object["files"].toArray())
        result->files << v.toString();
    for (QJsonValue const &v: object["stored"].toArray())
        if (richtext::isSafeRelativePath(v.toString()))
            result->stored << v.toString();
    result->pasteAs = object["pasteAs"].toString("auto");
    result->keepAll = object["keepAll"].toBool(false);
    result->storeFiles = object["storeFiles"].toBool(false);
    return result;
}


//**********************************************************************************************************************
//
//**********************************************************************************************************************
QJsonObject RichContent::toJson() const {
    QJsonArray array;
    for (Format const &f: formats)
        array.append(QJsonObject { { "name", f.name }, { "file", f.file } });
    return QJsonObject { { "formats", array }, { "files", QJsonArray::fromStringList(files) },
        { "stored", QJsonArray::fromStringList(stored) }, { "pasteAs", pasteAs }, { "keepAll", keepAll },
        { "storeFiles", storeFiles } };
}


//**********************************************************************************************************************
//
//**********************************************************************************************************************
QByteArray RichContent::bytes(QString const &file) const {
    if (blobs.contains(file))
        return blobs.value(file);
    QFile f(QDir(dir).filePath(file));
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}


//**********************************************************************************************************************
//
//**********************************************************************************************************************
QStringList RichContent::dataFiles() const {
    QStringList result;
    for (Format const &f: formats)
        result << f.file;
    return result + stored;
}


//**********************************************************************************************************************
//
//**********************************************************************************************************************
bool RichContent::writeTo(QString const &targetDir, bool adopt, QString *outError) {
    auto const fail = [&](QString const &what) {
        if (outError)
            *outError = QObject::tr("Could not save the rich content: %1").arg(QDir::toNativeSeparators(what));
        return false;
    };

    // copy the files the first time they are saved with "store a copy"
    if (storeFiles && stored.isEmpty()) {
        QList<QPair<QString, QString>> list;
        QString problem;
        for (qsizetype i = 0; i < files.size(); ++i) {
            if (!QFileInfo::exists(files[i]))
                problem = files[i];
            listFiles(files[i], QString("files/%1/%2").arg(i).arg(QFileInfo(files[i]).fileName()), list);
        }
        QStringList copied;
        for (auto const &[source, relative]: list) {
            QString const target = QDir(targetDir).filePath(relative);
            QDir().mkpath(QFileInfo(target).path());
            QFile::remove(target);
            if (!QFile::copy(source, target))
                problem = source;
            copied << relative;
        }
        if (problem.isEmpty())
            stored = copied;
        else { // keep the paths only: failing here would block every later save of the combo list
            storeFiles = false;
            QString const message = QObject::tr("A file could not be copied, the snippet keeps its path only:\n%1")
                .arg(QDir::toNativeSeparators(problem));
            globals::debugLog().addWarning(message);
            QTimer::singleShot(0, qApp, [message] { QMessageBox::warning(nullptr, QObject::tr("Beeftext"), message); });
        }
    }

    bool const sameDir = !dir.isEmpty() && QDir(dir) == QDir(targetDir);
    for (QString const &file: this->dataFiles()) {
        QString const target = QDir(targetDir).filePath(file);
        if (!blobs.contains(file) && (sameDir || QFileInfo::exists(target)))
            continue; // data never changes once written
        if (!blobs.contains(file) && !QFileInfo::exists(QDir(dir).filePath(file))) {
            globals::debugLog().addWarning(QString("Missing rich data file %1").arg(QDir(dir).filePath(file)));
            continue;
        }
        QDir().mkpath(QFileInfo(target).path());
        QByteArray const data = this->bytes(file);
        QFile out(target);
        if (!out.open(QIODevice::WriteOnly) || out.write(data) != data.size())
            return fail(target);
    }
    if (adopt) {
        dir = targetDir;
        blobs.clear();
    }
    return true;
}


//**********************************************************************************************************************
//
//**********************************************************************************************************************
void RichContent::keepFixedFormatsOnly() {
    for (qsizetype i = formats.size() - 1; i >= 0; --i) {
        if (isFixedFormat(formats[i].name))
            continue;
        blobs.remove(formats[i].file);
        formats.removeAt(i);
    }
}


//**********************************************************************************************************************
//
//**********************************************************************************************************************
bool RichContent::hasFormat(QString const &name) const {
    return std::any_of(formats.begin(), formats.end(), [&](Format const &f) { return f.name == name; });
}


bool RichContent::hasImage() const {
    return this->hasFormat(stdName(CF_DIB)) || this->hasFormat(kPng);
}


bool RichContent::hasText() const {
    return this->hasFormat(stdName(CF_UNICODETEXT));
}


//**********************************************************************************************************************
//
//**********************************************************************************************************************
bool RichContent::suggestKeepFormatting() const {
    if (!files.isEmpty() || (this->hasImage() && !this->hasText()))
        return true;
    QString const h = this->html();
    return h.contains("<table", Qt::CaseInsensitive) || h.contains("<img", Qt::CaseInsensitive);
}


//**********************************************************************************************************************
//
//**********************************************************************************************************************
QString RichContent::html() const {
    for (Format const &f: formats)
        if (f.name == kHtml)
            return richtext::cfHtmlBody(this->bytes(f.file));
    return QString();
}


//**********************************************************************************************************************
//
//**********************************************************************************************************************
QImage RichContent::image() const {
    for (Format const &f: formats)
        if (f.name == kPng)
            return QImage::fromData(this->bytes(f.file), "PNG");
    for (Format const &f: formats) {
        if (f.name != stdName(CF_DIB))
            continue;
        // a DIB is a BMP file without its 14 byte file header
        QByteArray const dib = this->bytes(f.file);
        if (dib.size() < qsizetype(sizeof(BITMAPINFOHEADER)))
            break;
        BITMAPINFOHEADER info;
        memcpy(&info, dib.constData(), sizeof(info));
        quint32 colors = info.biClrUsed;
        if (!colors && info.biBitCount <= 8)
            colors = 1u << info.biBitCount;
        quint32 offset = 14 + info.biSize + colors * 4;
        if (info.biCompression == BI_BITFIELDS && info.biSize == sizeof(BITMAPINFOHEADER))
            offset += 12;
        BITMAPFILEHEADER const header { 0x4d42, DWORD(14 + dib.size()), 0, 0, offset };
        return QImage::fromData(QByteArray(reinterpret_cast<char const *>(&header), 14) + dib, "BMP");
    }
    return QImage();
}


//**********************************************************************************************************************
//
//**********************************************************************************************************************
QImage RichContent::thumbnail() const {
    if (thumbnail_.isNull()) {
        QImage const full = this->image();
        if (!full.isNull())
            thumbnail_ = full.scaled(64, 40, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    return thumbnail_;
}


//**********************************************************************************************************************
//
//**********************************************************************************************************************
QString RichContent::marker() const {
    char32_t const c = !files.isEmpty() ? U'\U0001F4CE' // paper clip
                       : (this->hasImage() && !this->hasText()) ? U'\U0001F5BC' // picture
                       : U'✎'; // pencil: formatted text
    return QString::fromUcs4(&c, 1);
}


//**********************************************************************************************************************
//
//**********************************************************************************************************************
QString RichContent::placeholderText() const {
    if (!files.isEmpty())
        return files.join('\n');
    return this->hasImage() ? QObject::tr("[Image]") : QObject::tr("[Formatted content]");
}


//**********************************************************************************************************************
//
//**********************************************************************************************************************
QList<QPair<QString, qint64>> RichContent::sizes() const {
    QList<QPair<QString, qint64>> result;
    for (Format const &f: formats) {
        QString name = f.name;
        if (name == stdName(CF_UNICODETEXT)) name = "Plain text";
        else if (name == stdName(CF_DIB)) name = "Image (DIB)";
        else if (name == stdName(CF_HDROP)) name = "File list";
        qint64 const size = blobs.contains(f.file) ? blobs.value(f.file).size()
                                                   : QFileInfo(QDir(dir).filePath(f.file)).size();
        result.append({ name, size });
    }
    return result;
}


//**********************************************************************************************************************
//
//**********************************************************************************************************************
qint64 RichContent::totalSize() const {
    qint64 total = 0;
    for (auto const &s: this->sizes())
        total += s.second;
    if (storeFiles) {
        QList<QPair<QString, QString>> list;
        for (QString const &path: files)
            listFiles(path, "x", list);
        for (auto const &entry: list)
            total += QFileInfo(entry.first).size();
    }
    return total;
}


//**********************************************************************************************************************
//
//**********************************************************************************************************************
bool shouldPasteRich(RichContent const &content, QString const &exe) {
    if (PreferencesManager::instance().useLegacyCopyPaste())
        return false;
    if (content.pasteAs == "plain")
        return false;
    if (content.pasteAs == "rich" || content.pasteAs == "image")
        return true;
    if (!content.hasText() && content.files.isEmpty())
        return true; // an image has no plain text alternative
    return !globals::plainTextApplications().filter(exe) && !globals::sensitiveApplications().filter(exe);
}


//**********************************************************************************************************************
//
//**********************************************************************************************************************
bool pasteRich(RichContent const &content, QString const *text, QByteArray const *cfHtml, QString *outError) {
    auto const fail = [&](QString const &message) {
        if (outError)
            *outError = message;
        return false;
    };

    // we gather the data first, so that nothing touches the clipboard if something is missing
    QList<QPair<UINT, QByteArray>> data;
    if (!content.files.isEmpty()) {
        QStringList paths;
        for (qsizetype i = 0; i < content.files.size(); ++i) {
            QString const path = content.storeFiles && !content.stored.isEmpty()
                ? QDir(content.dir).filePath(QString("files/%1/%2").arg(i).arg(QFileInfo(content.files[i]).fileName()))
                : content.files[i];
            if (!QFileInfo::exists(path))
                return fail(QObject::tr("This snippet cannot be pasted because a file is missing:\n%1")
                    .arg(QDir::toNativeSeparators(path)));
            paths << path;
        }
        data.append({ CF_HDROP, dropFromPaths(paths) });
    } else if (text && cfHtml) {
        QString const crlf = ensureStringHasCRLFLineEndings(*text);
        data.append({ CF_UNICODETEXT,
            QByteArray(reinterpret_cast<char const *>(crlf.utf16()), (crlf.size() + 1) * 2) });
        data.append({ formatId(kHtml), *cfHtml });
    } else {
        for (RichContent::Format const &f: content.formats) {
            if (content.pasteAs == "image" && f.name != stdName(CF_DIB) && f.name != kPng)
                continue;
            QByteArray const bytes = content.bytes(f.file);
            if (!bytes.isEmpty())
                data.append({ formatId(f.name), bytes });
        }
    }
    if (data.isEmpty())
        return fail(QObject::tr("The data of this rich snippet is missing."));

    PreferencesManager const &prefs = PreferencesManager::instance();
    ClipboardManager &clipboard = ClipboardManager::instance();
    bool const restore = prefs.restoreClipboardAfterSubstitution();
    if (restore)
        clipboard.backupClipboard();
    if (!openClipboardWithRetry())
        return fail(QObject::tr("The clipboard is in use by another application."));
    EmptyClipboard();
    qint64 total = 0;
    for (auto const &[id, bytes]: data) {
        if (!setClipboardBytes(id, bytes))
            globals::debugLog().addWarning(QString("Could not put clipboard format %1").arg(id));
        total += bytes.size();
    }
    // keep the content out of the Windows clipboard history and cloud sync
    setClipboardBytes(RegisterClipboardFormatW(L"ExcludeClipboardContentFromMonitorProcessing"), QByteArray(4, '\0'));
    CloseClipboard();

    if (prefs.useShiftInsertForPasting())
        renderShortcut(std::make_shared<Shortcut>(Qt::ShiftModifier, Qt::Key_Insert));
    else
        renderShortcut(std::make_shared<Shortcut>(Qt::ControlModifier, Qt::Key_V));

    // big content takes longer to be read by the target application
    int const delay = 1000 + int(qMin<qint64>(total / 5000, 15000));
    QTimer::singleShot(delay, &clipboard,
        restore ? &ClipboardManager::restoreClipboard : &ClipboardManager::clearClipboard);
    return true;
}
