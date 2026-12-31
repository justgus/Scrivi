#pragma once

// SP-218 Q8 — what an import kept only as text, or left out: the Mac's `ImportNotes.sentences`, word for word. Shared by
// File ▸ Import ▸ Manuscript… and the Hall's Add a Completed Work… (SP-278), which read files the same way. Header-only.

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

// Q8: what the import kept only as text, or left out — the Mac's `tellNotes`, word for word.
inline QString importNotes(const QVariantList& report)
{
    QStringList out;
    for (const QVariant& v : report) {
        const QVariantMap n = v.toMap();
        const int count = n.value(QStringLiteral("count")).toInt();
        const QString kind = n.value(QStringLiteral("kind")).toString(), example = n.value(QStringLiteral("example")).toString();
        const QString lines = count == 1 ? QObject::tr("1 line") : QObject::tr("%1 lines").arg(count);
        const auto many = [count](const QString& one, const QString& more) {
            return count == 1 ? QObject::tr("1 %1").arg(one) : QObject::tr("%1 %2").arg(count).arg(more);
        };
        if (kind == QLatin1String("encodingGuessed")) {
            out << QObject::tr("It was read as Windows-1252 text. If accented letters look wrong, it used another encoding.");
        } else if (kind == QLatin1String("hardWrapped")) {
            out << QObject::tr("Its lines look hard-wrapped. Every line break was kept, so paragraphs may break mid-sentence.");
        } else if (kind == QLatin1String("byline")) {
            out << QObject::tr("The byline “%1” was left out: a project’s authors are set in Authors.").arg(example);
        } else if (kind == QLatin1String("link")) {
            out << QObject::tr("%1 with links, kept as text (first: “%2”).").arg(lines, example);
        } else if (kind == QLatin1String("image")) {
            out << QObject::tr("%1 with images, kept as text — pictures are not imported (first: “%2”).").arg(lines, example);
        } else if (kind == QLatin1String("code")) {
            out << QObject::tr("%1 of code, kept as text (first: “%2”).").arg(lines, example);
        } else if (kind == QLatin1String("blockQuote")) {
            out << QObject::tr("%1 quoted with “>”, kept as text (first: “%2”).").arg(lines, example);
        } else if (kind == QLatin1String("html")) {
            out << QObject::tr("%1 with HTML, kept as text (first: “%2”).").arg(lines, example);
        } else if (kind == QLatin1String("table")) {
            out << QObject::tr("%1 of a table, kept as text (first: “%2”).").arg(lines, example);
        // SP-219: a Word document's
        } else if (kind == QLatin1String("picture")) {
            out << QObject::tr("%1 left out — pictures are not imported (first: in “%2”).").arg(many(QObject::tr("picture"), QObject::tr("pictures")), example);
        } else if (kind == QLatin1String("docxTable")) {
            out << QObject::tr("%1: the text was kept, cell by cell, as paragraphs (first: “%2”).").arg(many(QObject::tr("table"), QObject::tr("tables")), example);
        } else if (kind == QLatin1String("footnote")) {
            out << QObject::tr("%1 left out (first: in “%2”).").arg(many(QObject::tr("footnote"), QObject::tr("footnotes")), example);
        } else if (kind == QLatin1String("endnote")) {
            out << QObject::tr("%1 left out (first: in “%2”).").arg(many(QObject::tr("endnote"), QObject::tr("endnotes")), example);
        } else if (kind == QLatin1String("comment")) {
            out << QObject::tr("%1 left out (first: on “%2”).").arg(many(QObject::tr("comment"), QObject::tr("comments")), example);
        } else if (kind == QLatin1String("textBox")) {
            out << QObject::tr("%1 left out, with their text (first: in “%2”).").arg(many(QObject::tr("text box"), QObject::tr("text boxes")), example);
        } else if (kind == QLatin1String("equation")) {
            out << QObject::tr("%1 left out (first: in “%2”).").arg(many(QObject::tr("equation"), QObject::tr("equations")), example);
        } else if (kind == QLatin1String("headerFooter")) {
            out << QObject::tr("Headers and footers were left out (first: “%1”).").arg(example);
        } else if (kind == QLatin1String("formatting")) {
            out << QObject::tr("%1 with formatting Inkwyn does not keep — underline, strikethrough, colour, fonts, sizes or alignment — kept as plain text (first: “%2”).").arg(lines, example);
        // SP-220: a Scrivener project's
        } else if (kind == QLatin1String("outsideDraft")) {
            out << QObject::tr("%1 left out: only the Draft is imported, not Research, the Trash or anything else outside it (first: “%2”).").arg(many(QObject::tr("item"), QObject::tr("items")), example);
        } else if (kind == QLatin1String("notCompiled")) {
            out << QObject::tr("%1 marked not to include in compile, imported all the same (first: “%2”).").arg(many(QObject::tr("document"), QObject::tr("documents")), example);
        } else if (kind == QLatin1String("parts")) {
            out << QObject::tr("%1 above the chapters left out; their chapters are kept (first: “%2”).").arg(many(QObject::tr("folder"), QObject::tr("folders")), example);
        } else if (kind == QLatin1String("label")) {
            out << QObject::tr("%1 left out (first: on “%2”).").arg(many(QObject::tr("label"), QObject::tr("labels")), example);
        } else if (kind == QLatin1String("status")) {
            out << QObject::tr("%1 Inkwyn has no place for left out (first: %2).").arg(many(QObject::tr("status"), QObject::tr("statuses")), example);
        } else if (kind == QLatin1String("documentNotes")) {
            out << QObject::tr("Notes on %1 left out (first: “%2”).").arg(many(QObject::tr("document"), QObject::tr("documents")), example);
        } else if (kind == QLatin1String("snapshots")) {
            out << QObject::tr("Snapshots of %1 left out (first: “%2”).").arg(many(QObject::tr("document"), QObject::tr("documents")), example);
        } else if (kind == QLatin1String("customMetadata")) {
            out << QObject::tr("Custom metadata on %1 left out (first: “%2”).").arg(many(QObject::tr("document"), QObject::tr("documents")), example);
        } else if (kind == QLatin1String("documentLink")) {
            out << QObject::tr("%1 to other documents, kept as text (first: in “%2”).").arg(many(QObject::tr("link"), QObject::tr("links")), example);
        } else if (kind == QLatin1String("media")) {
            out << QObject::tr("%1 in the Draft left out — pictures, PDFs and other files are not imported (first: “%2”).").arg(many(QObject::tr("file"), QObject::tr("files")), example);
        } else if (kind == QLatin1String("notRtf")) {
            out << QObject::tr("%1 Inkwyn could not read as RTF, left out (first: “%2”).").arg(many(QObject::tr("document"), QObject::tr("documents")), example);
        // T-0784: an ePub's
        } else if (kind == QLatin1String("bookPages")) {
            out << QObject::tr("%1 left out: %2.").arg(many(QObject::tr("page of the book’s own"), QObject::tr("pages of the book’s own")), example);
        } else if (kind == QLatin1String("unreadablePart")) {
            out << QObject::tr("%1 of the book could not be read, left out (first: “%2”).").arg(many(QObject::tr("part"), QObject::tr("parts")), example);
        } else {
            out << QObject::tr("%1: %2 (first: “%3”).").arg(lines, kind, example);
        }
    }
    return out.join(QStringLiteral("\n\n"));
}
