/// \file
/// \brief The rich content section of the combo dialog: preview and options.

#ifndef BEEFTEXT_RICH_PANEL_H
#define BEEFTEXT_RICH_PANEL_H


#include "RichContent.h"


//**********************************************************************************************************************
/// \brief Works on a copy of the content, so that cancelling the dialog changes nothing.
//**********************************************************************************************************************
class RichPanel : public QGroupBox {
public:
    RichPanel(RichContent const &content, bool secret, QWidget *snippetEditor, QWidget *parent)
        : QGroupBox(QObject::tr("Rich content"), parent), content_(std::make_shared<RichContent>(content)) {
        bool const fresh = !content.blobs.isEmpty(); // not saved yet
        auto *layout = new QVBoxLayout(this);
        auto *options = new QHBoxLayout;
        keep_ = new QCheckBox(QObject::tr("Keep formatting"), this);
        keep_->setChecked(!fresh || content.suggestKeepFormatting());
        keepAll_ = new QCheckBox(QObject::tr("Keep all formats"), this);
        keepAll_->setChecked(content.keepAll);
        pasteAs_ = new QComboBox(this);
        pasteAs_->addItem(QObject::tr("Paste: depends on application"), "auto");
        pasteAs_->addItem(QObject::tr("Paste: always all formats"), "rich");
        pasteAs_->addItem(QObject::tr("Paste: plain text"), "plain");
        if (content.hasImage())
            pasteAs_->addItem(QObject::tr("Paste: image"), "image");
        pasteAs_->setCurrentIndex(qMax(0, pasteAs_->findData(content.pasteAs)));
        options->addWidget(keep_);
        options->addWidget(keepAll_);
        options->addWidget(pasteAs_);
        options->addStretch();
        layout->addLayout(options);
        if (!content.files.isEmpty()) {
            storeFiles_ = new QCheckBox(QObject::tr("Store a copy of the files"), this);
            storeFiles_->setChecked(content.storeFiles);
            storeFiles_->setEnabled(content.stored.isEmpty());
            layout->addWidget(storeFiles_);
        }

        QStringList list;
        for (auto const &[name, size]: content.sizes())
            list << QString("%1 (%2)").arg(name, QLocale().formattedDataSize(size));
        auto *info = new QLabel(list.join(", "), this);
        info->setWordWrap(true);
        layout->addWidget(info);

        QWidget *preview = this->createPreview();
        preview->setFixedHeight(160);
        layout->addWidget(preview);
        if (secret) {
            auto *reveal = new QPushButton(QObject::tr("Reveal preview"), this);
            reveal->setAutoDefault(false);
            preview->hide();
            QObject::connect(reveal, &QPushButton::clicked, preview, [preview, reveal] {
                preview->show();
                reveal->hide();
            });
            layout->addWidget(reveal, 0, Qt::AlignLeft);
        } else if (!content.html().isEmpty()) {
            auto *browser = new QPushButton(QObject::tr("Open preview in browser"), this);
            browser->setAutoDefault(false);
            QObject::connect(browser, &QPushButton::clicked, this, [this] { this->openInBrowser(); });
            layout->addWidget(browser, 0, Qt::AlignLeft);
        }

        auto const update = [this, snippetEditor](bool keep) {
            keepAll_->setEnabled(keep && !content_->blobs.isEmpty()); // dropped formats cannot be recovered later
            pasteAs_->setEnabled(keep);
            snippetEditor->setEnabled(!keep); // editing the text would not change the formatted content
        };
        QObject::connect(keep_, &QCheckBox::toggled, this, update);
        update(keep_->isChecked());
    }

    /// \brief The content to store in the combo, null if the user does not keep the formatting.
    std::shared_ptr<RichContent> result() const {
        if (!keep_->isChecked())
            return nullptr;
        auto content = std::make_shared<RichContent>(*content_);
        content->keepAll = keepAll_->isChecked();
        content->pasteAs = pasteAs_->currentData().toString();
        content->storeFiles = storeFiles_ && storeFiles_->isChecked();
        if (!content->keepAll && !content->blobs.isEmpty())
            content->keepFixedFormatsOnly();
        return content;
    }

    /// \brief Ask before saving more than 10 MB.
    static bool confirmSize(RichContent const &content, QWidget *parent) {
        qint64 const total = content.totalSize();
        if (content.blobs.isEmpty() || total <= 10 * 1024 * 1024)
            return true;
        QStringList lines;
        for (auto const &[name, size]: content.sizes())
            lines << QString("%1: %2").arg(name, QLocale().formattedDataSize(size));
        return QMessageBox::Yes == QMessageBox::question(parent, QObject::tr("Large snippet"),
            QObject::tr("This snippet is %1:\n\n%2\n\nSave it anyway?").arg(QLocale().formattedDataSize(total),
                lines.join('\n')), QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    }

private:
    QWidget *createPreview() {
        QString const html = content_->html();
        if (html.isEmpty() && content_->hasImage()) {
            auto *label = new QLabel(this);
            label->setAlignment(Qt::AlignCenter);
            label->setPixmap(QPixmap::fromImage(content_->image().scaled(480, 160, Qt::KeepAspectRatio,
                Qt::SmoothTransformation)));
            return label;
        }
        auto *view = new QTextBrowser(this);
        view->setOpenLinks(false);
        if (!content_->files.isEmpty())
            view->setPlainText(content_->files.join('\n'));
        else if (!html.isEmpty())
            view->setHtml(html);
        else
            view->setPlainText(QObject::tr("No preview for this content."));
        return view;
    }

    void openInBrowser() const {
        QString html = content_->html();
        // the content may come from an imported file: no scripts, nothing loaded from the network
        static QRegularExpression const scriptRx(R"(<script.*?</script\s*>)",
            QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption);
        html.remove(scriptRx);
        html.prepend("<meta charset=\"utf-8\"><meta http-equiv=\"Content-Security-Policy\" "
                     "content=\"default-src 'none'; img-src data: file:; style-src 'unsafe-inline'\">");
        QString const path = QDir(QStandardPaths::writableLocation(QStandardPaths::TempLocation))
            .filePath("beeftext_preview.html");
        QFile file(path);
        if (file.open(QIODevice::WriteOnly) && file.write(html.toUtf8()) >= 0) {
            file.close();
            QDesktopServices::openUrl(QUrl::fromLocalFile(path));
        }
    }

    std::shared_ptr<RichContent> content_;
    QCheckBox *keep_ { nullptr };
    QCheckBox *keepAll_ { nullptr };
    QCheckBox *storeFiles_ { nullptr };
    QComboBox *pasteAs_ { nullptr };
};


#endif // #ifndef BEEFTEXT_RICH_PANEL_H
