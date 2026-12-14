/// \file
/// \brief Rich snippet content: the clipboard formats of a combo, their storage and their pasting.

#ifndef BEEFTEXT_RICH_CONTENT_H
#define BEEFTEXT_RICH_CONTENT_H


//**********************************************************************************************************************
/// \brief The non plain-text part of a combo. Data lives in richdata/<combo uuid>/, and in blobs until saved.
//**********************************************************************************************************************
class RichContent {
public: // data types
    struct Format {
        QString name; ///< Registered format name, or "#<id>" for a standard format (registered IDs change per session)
        QString file; ///< Data file, relative to dir
    };

public: // static member functions
    /// forHistory: plain text too, fixed formats only, and nothing marked private
    static std::shared_ptr<RichContent> captureFromClipboard(bool forHistory = false); ///< nullptr if nothing to keep
    static std::shared_ptr<RichContent> fromJson(QJsonObject const &object);

public: // member functions
    QJsonObject toJson() const;
    QByteArray bytes(QString const &file) const; ///< From memory if not saved yet, else from disk
    QStringList dataFiles() const; ///< All data files, relative to dir
    bool writeTo(QString const &targetDir, bool adopt, QString *outError); ///< adopt: targetDir becomes our folder
    void keepFixedFormatsOnly(); ///< Drop all but text, HTML, RTF, image and files
    bool hasFormat(QString const &name) const;
    bool hasImage() const;
    bool hasText() const;
    bool isRich() const; ///< Has more than plain text
    bool suggestKeepFormatting() const; ///< Should "Keep formatting" be ticked for a fresh capture
    QString html() const; ///< The HTML, empty if none
    QImage image() const; ///< The image, null if none
    QImage thumbnail() const; ///< Small version of the image, cached
    QString marker() const; ///< Short symbol shown in lists
    QString placeholderText() const; ///< Plain text to use when the clipboard had none
    QList<QPair<QString, qint64>> sizes() const; ///< Name and size in bytes of each format
    qint64 totalSize() const;

public: // data members
    QList<Format> formats;
    QStringList files; ///< Paths of copied files
    QStringList stored; ///< Copies of the files, relative to dir: files/<index>/...
    QString dir; ///< Folder of the data files
    QString pasteAs { "auto" }; ///< auto, rich, plain or image
    bool keepAll { false };
    bool storeFiles { false };
    QMap<QString, QByteArray> blobs; ///< Data not written to disk yet

private:
    mutable QImage thumbnail_;
};


/// \brief Should this content be pasted with its formats in the given application, rather than as plain text.
bool shouldPasteRich(RichContent const &content, QString const &exe);

/// \brief Put the formats on the clipboard and send the paste shortcut. The keyboard hook must be disabled.
/// \param[in] text,cfHtml If not null, paste only these two formats (snippets with variables).
bool pasteRich(RichContent const &content, QString const *text, QByteArray const *cfHtml, QString *outError);


#endif // #ifndef BEEFTEXT_RICH_CONTENT_H
