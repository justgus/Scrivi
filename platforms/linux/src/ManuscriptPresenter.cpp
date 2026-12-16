#include "ManuscriptPresenter.hpp"

#include <QFontMetricsF>
#include <QGuiApplication>
#include <QPalette>
#include <QScreen>
#include <QTextBlock>
#include <QTextDocument>

#include "ManuscriptEscapes.hpp"
#include "ManuscriptLayout.hpp"
#include "SceneDocument.hpp"
#include "ThemeColours.hpp"

#include <algorithm>

ManuscriptPresenter::ManuscriptPresenter(Analyzer analyzer, QObject* parent)
    : QSyntaxHighlighter(parent), analyzer_(std::move(analyzer))
{
}

ManuscriptPresenter::~ManuscriptPresenter()
{
    disconnect(edits_);
    setDocument(nullptr);
}

void ManuscriptPresenter::attach(QTextDocument* document)
{
    disconnect(edits_);
    revealedLines_.clear();
    revealedSpans_.clear();
    setDocument(document);
    if (document != nullptr) {
        // Connected AFTER QSyntaxHighlighter's own handler (setDocument connects first), so the edited
        // line is already re-highlighted when the rest of its Markdown block is.
        edits_ = connect(document, &QTextDocument::contentsChange, this, &ManuscriptPresenter::onContentsChange);
    }
}

double ManuscriptPresenter::headingScale(int level)
{
    switch (level) {
    case 1: return 22.0 / 13.0;
    case 2: return 18.0 / 13.0;
    case 3: return 16.0 / 13.0;
    default: return 1.0;
    }
}

int ManuscriptPresenter::sceneOf(const QTextBlock& b) const
{
    if (sceneDoc_ == nullptr) {
        return 0;
    }
    return sceneDoc_->sceneIndexForEditablePosition(b.position());
}

std::optional<ManuscriptPresenter::Block> ManuscriptPresenter::blockAt(int pos) const
{
    const QTextDocument* doc = document();
    if (doc == nullptr) {
        return std::nullopt;
    }
    const QTextBlock line = doc->findBlock(pos);
    const int scene = line.isValid() ? sceneOf(line) : -1;
    if (scene < 0 || ManuscriptEscapes::isBlankLine(line.text())) {
        return std::nullopt;
    }
    auto inBlock = [&](const QTextBlock& b) {
        return b.isValid() && !ManuscriptEscapes::isBlankLine(b.text()) && sceneOf(b) == scene;
    };
    QTextBlock first = line;
    while (inBlock(first.previous())) {
        first = first.previous();
    }
    QTextBlock last = line;
    while (inBlock(last.next())) {
        last = last.next();
    }
    Block out;
    out.start = first.position();
    for (QTextBlock b = first;; b = b.next()) {
        out.text += b.text();
        if (b == last) {
            break;
        }
        out.text += QLatin1Char('\n');
    }
    if (last.next().isValid()) {
        out.text += QLatin1Char('\n');
    }
    out.end = out.start + out.text.size();
    return out;
}

const ManuscriptPresenter::Info& ManuscriptPresenter::info(const QString& text) const
{
    auto hit = cache_.constFind(text);
    if (hit != cache_.constEnd()) {
        return *hit;
    }
    if (cache_.size() > 4096) {
        cache_.clear();
    }
    Info in;
    if (text.contains(QLatin1Char('\\'))) {
        // E1, unchanged (Apple's `info`): one line at a time; a line-end backslash is a hidden HARD BREAK
        // only when a line of the same block follows it (EP-045 AC6, Q1 = (a)).
        int start = 0;
        while (start < text.size()) {
            const int nl = text.indexOf(QLatin1Char('\n'), start);
            const int end = nl < 0 ? text.size() : nl + 1;
            const bool continues = end < text.size();
            for (int off : ManuscriptEscapes::hiddenBackslashes(text.mid(start, end - start), continues)) {
                in.escapes.insert(start + off);
            }
            start = end;
        }
    }
    ++analyzerCalls_;
    in.a = analyzer_ ? analyzer_(text) : MarkdownAnalysis{};
    return *cache_.insert(text, in);
}

std::optional<ManuscriptPresenter::Stop> ManuscriptPresenter::stopAt(int i) const
{
    const auto b = blockAt(i);
    if (!b || i >= b->end) {
        return std::nullopt;
    }
    const Info& in = info(b->text);
    const int rel = i - b->start;
    if (in.escapes.contains(rel)) {
        return Stop{i, i + 1, StopKind::Escape};
    }
    for (const auto& h : in.a.headings) {
        if (h.prefix.contains(rel)) {
            return Stop{b->start + h.prefix.start, b->start + h.prefix.end, StopKind::Prefix};
        }
    }
    for (const auto& li : in.a.listItems) {
        if (li.prefix.contains(rel)) {
            return Stop{b->start + li.prefix.start, b->start + li.prefix.end, StopKind::ListPrefix};
        }
    }
    for (const auto& m : in.a.markers) {
        if (m.range.contains(rel)) {
            return Stop{b->start + m.range.start, b->start + m.range.end, m.opens ? StopKind::Opener : StopKind::Closer};
        }
    }
    return std::nullopt;
}

// ── The reveal ───────────────────────────────────────────────────────────────────────────────────

QVector<MarkdownRange> ManuscriptPresenter::revealSpans(int selStart, int selEnd) const
{
    // Apple's `revealSpans`: a span shows its markers while a selection end sits at its FIRST or LAST
    // character — right after an opening marker or right before a closing one.
    QVector<MarkdownRange> out;
    QSet<int> ends{selStart, selEnd};
    for (int c : ends) {
        const auto b = blockAt(c);
        if (!b) {
            continue;
        }
        const Info& in = info(b->text);
        const int rel = c - b->start;
        bool atEdge = false;
        for (const auto& m : in.a.markers) {
            if (m.opens ? m.range.end == rel : m.range.start == rel) {
                atEdge = true;
                break;
            }
        }
        if (!atEdge) {
            continue;
        }
        for (const auto& s : in.a.spans) {
            const MarkdownRange g{b->start + s.start, b->start + s.end};
            if (g.start < c && c < g.end && !out.contains(g)) {
                out.append(g);
            }
        }
    }
    return out;
}

void ManuscriptPresenter::reveal(int selStart, int selEnd)
{
    const QTextDocument* doc = document();
    if (doc == nullptr) {
        return;
    }
    // Hints OFF: nothing is revealed ([SP-182]).
    const QSet<int> lines = hintsEnabled_ ? QSet<int>{doc->findBlock(selStart).blockNumber(), doc->findBlock(selEnd).blockNumber()}
                                          : QSet<int>{};
    const QVector<MarkdownRange> spans = hintsEnabled_ ? revealSpans(selStart, selEnd) : QVector<MarkdownRange>{};
    if (lines == revealedLines_ && spans == revealedSpans_) {
        return;
    }
    const QSet<int> previousLines = revealedLines_;
    const QVector<MarkdownRange> previousSpans = revealedSpans_;
    revealedLines_ = lines;
    revealedSpans_ = spans;
    // Only lines whose drawing changes: a line that gained or lost the reveal and carries a heading,
    // and every line of a span that gained or lost it.
    QSet<int> touched;
    for (int n : (previousLines - lines) + (lines - previousLines)) {
        const QTextBlock line = doc->findBlockByNumber(n);
        if (const auto b = line.isValid() ? blockAt(line.position()) : std::nullopt;
            b && !info(b->text).a.headings.isEmpty()) {
            touched.insert(n);
        }
    }
    for (const auto& r : previousSpans + spans) {
        if (previousSpans.contains(r) && spans.contains(r)) {
            continue;
        }
        for (QTextBlock line = doc->findBlock(r.start); line.isValid() && line.position() < r.end; line = line.next()) {
            touched.insert(line.blockNumber());
        }
    }
    for (int n : touched) {
        rehighlightBlock(doc->findBlockByNumber(n));
    }
}

void ManuscriptPresenter::setHintsEnabled(bool on, int selStart, int selEnd)
{
    if (on == hintsEnabled_) {
        return;
    }
    hintsEnabled_ = on;
    reveal(selStart, selEnd);   // re-presents only what was (or will be) revealed: no edit, no history event
}

bool ManuscriptPresenter::isHidden(int i) const
{
    const auto stop = stopAt(i);
    if (!stop) {
        return false;
    }
    switch (stop->kind) {
    case StopKind::Escape: return true;
    case StopKind::ListPrefix: return false;   // [SP-163] Q7: always visible, dimmed
    case StopKind::Prefix: return !lineRevealed(document()->findBlock(i).blockNumber());
    case StopKind::Opener:
    case StopKind::Closer:
        for (const auto& s : revealedSpans_) {
            if (s.contains(i)) {
                return false;
            }
        }
        return true;
    }
    return false;
}

QVector<int> ManuscriptPresenter::hiddenAtRest(const QString& blockText) const
{
    const Info& in = info(blockText);
    QSet<int> hidden = in.escapes;
    for (const auto& h : in.a.headings) {
        for (int k = h.prefix.start; k < h.prefix.end; ++k) {
            hidden.insert(k);
        }
    }
    for (const auto& m : in.a.markers) {
        for (int k = m.range.start; k < m.range.end; ++k) {
            hidden.insert(k);
        }
    }
    QVector<int> out(hidden.begin(), hidden.end());
    std::sort(out.begin(), out.end());
    return out;
}

QString ManuscriptPresenter::presentedFirstLine(const QString& sceneText) const
{
    auto lineAt = [&](int from) {
        const int nl = sceneText.indexOf(QLatin1Char('\n'), from);
        return nl < 0 ? sceneText.size() : nl;
    };
    int start = 0;
    while (start < sceneText.size() && ManuscriptEscapes::isBlankLine(sceneText.mid(start, lineAt(start) - start))) {
        start = lineAt(start) + 1;
    }
    if (start >= sceneText.size()) {
        return {};
    }
    // The whole block, so an emphasis pair that closes on a later line is still a pair.
    int end = lineAt(start);
    while (end < sceneText.size() && !ManuscriptEscapes::isBlankLine(sceneText.mid(end + 1, lineAt(end + 1) - end - 1))) {
        end = lineAt(end + 1);
    }
    const QString block = sceneText.mid(start, end - start);
    const QVector<int> hidden = hiddenAtRest(block);
    QString presented;
    presented.reserve(block.size());
    for (int k = 0, h = 0; k < block.size(); ++k) {
        if (h < hidden.size() && hidden[h] == k) {
            ++h;
            continue;
        }
        presented += block[k];
    }
    for (const QString& line : presented.split(QLatin1Char('\n'))) {
        if (!line.trimmed().isEmpty()) {
            return line;
        }
    }
    return {};
}

// ── Drawing ──────────────────────────────────────────────────────────────────────────────────────

void ManuscriptPresenter::hide(int start, int count, const QString& text)
{
    // W3 (design §2.4): hidden, with no width. ✅ [I-0349] (SP-217): at ~1 px in the manuscript's own face, its advance
    // cancelled by letter spacing. ⛔ Never 0.01 pt (0 px): the face then yields no glyph and Qt opens every fallback font in
    // turn — 9.5 s for a 3-scene manuscript on a desktop with 2,278 fonts. Same residue as 0.01 pt (SP-217 spike).
    QFont onePixel = document()->defaultFont();
    onePixel.setPointSizeF(0.75);
    const QFontMetricsF metrics(onePixel);
    QTextCharFormat f;
    f.setFontPointSize(0.75);
    f.setForeground(Qt::transparent);
    f.setFontLetterSpacingType(QFont::AbsoluteSpacing);
    for (int k = start; k < start + count && k < text.size(); ++k) {
        f.setFontLetterSpacing(-metrics.horizontalAdvance(text.at(k)));
        setFormat(k, 1, f);
    }
}

QTextCharFormat ManuscriptPresenter::dimmedFormat() const
{
    // Apple: `revealedPrefixAttributes` — the body font, `tertiaryLabelColor`. Linux's deemphasised colour.
    QTextCharFormat f;
    f.setFontPointSize(document()->defaultFont().pointSizeF());
    f.setFontWeight(QFont::Normal);
    f.setFontItalic(false);
    f.setForeground(ThemeColours::deemphasised(QGuiApplication::palette()));
    return f;
}

QTextCharFormat ManuscriptPresenter::chapterTitleFormat() const
{
    // ✅ EP-047 P7, P9 ([SP-182]): a chapter title is Heading 1, in the face, in the text colour (Apple: `chapterTitleFont`).
    QTextCharFormat f;
    f.setFontPointSize(document()->defaultFont().pointSizeF() * headingScale(1));
    f.setFontWeight(QFont::Bold);
    return f;
}

// ✅ Apple's `isBody`: a block is BODY TEXT unless it opens with a heading or a list item, or is a quote, a table or a fence.
bool ManuscriptPresenter::isBody(const Block& b) const
{
    const MarkdownAnalysis& a = info(b.text).a;
    if (std::any_of(a.headings.cbegin(), a.headings.cend(), [](const auto& h) { return h.line.start == 0; })
        || std::any_of(a.listItems.cbegin(), a.listItems.cend(), [](const auto& li) { return li.line.start == 0; })) {
        return false;
    }
    int i = 0;
    while (i < b.text.size() && b.text.at(i) == QLatin1Char(' ')) {
        ++i;
    }
    const QStringView rest = QStringView(b.text).mid(i);
    return !(rest.startsWith(u'>') || rest.startsWith(u'|') || rest.startsWith(u"```") || rest.startsWith(u"~~~"));
}

// ✅ Apple's P10 book rule: the PREVIOUS block in the SAME scene (blank lines skipped) is body text — false at a scene's
// start and after a chapter title (neither is scene text).
bool ManuscriptPresenter::followsBody(const Block& b) const
{
    const QTextDocument* doc = document();
    const QTextBlock first = doc->findBlock(b.start);
    const int scene = sceneOf(first);
    for (QTextBlock p = first.previous(); p.isValid() && sceneOf(p) == scene; p = p.previous()) {
        if (!ManuscriptEscapes::isBlankLine(p.text())) {
            const auto prev = blockAt(p.position());
            return prev && isBody(*prev);
        }
    }
    return false;
}

// What `ManuscriptLayout` draws this line with (Apple: the paragraph style `textParagraphWith` gives it).
ManuscriptLineStyle* ManuscriptPresenter::lineStyle(const QTextBlock& line, const QString& text) const
{
    using T = ManuscriptTypography;
    auto* style = new ManuscriptLineStyle;
    const QScreen* screen = QGuiApplication::primaryScreen();
    const double body = document()->defaultFont().pointSizeF() * (screen != nullptr ? screen->logicalDotsPerInchY() : 96.0) / 72.0;
    const bool indenting = indent_ != T::ParagraphIndent::None;
    style->pitch = body * T::kLineSpacing;
    if (sceneDoc_ != nullptr && sceneOf(line) < 0) {
        if (!ManuscriptEscapes::isBlankLine(text)) {
            style->pitch = body * headingScale(1) * T::kHeadingLineSpacing;   // a chapter title: Heading 1's line
        }
        return style;   // a scene separator: a body line
    }
    if (ManuscriptEscapes::isBlankLine(text)) {
        if (indenting) {
            style->pitch = body * T::kLineSpacing * T::kGapFraction;   // P10: the stored blank line as a small gap
        }
        return style;
    }
    const auto b = blockAt(line.position());
    if (!b) {
        return style;
    }
    const int off = line.position() - b->start;
    for (const auto& h : info(b->text).a.headings) {
        if (h.line.start == off) {
            style->pitch = body * headingScale(h.level) * T::kHeadingLineSpacing;   // P9: a heading on its own line height
        }
    }
    if (off == 0 && indenting && isBody(*b) && (indent_ == T::ParagraphIndent::Every || followsBody(*b))) {
        style->indent = indentEm_ * body;
    }
    return style;
}

void ManuscriptPresenter::highlightBlock(const QString& text)
{
    const QTextBlock line = currentBlock();
    setCurrentBlockUserData(lineStyle(line, text));   // ✅ [SP-183]: user data is never a document edit
    const auto b = blockAt(line.position());
    if (!b && sceneDoc_ != nullptr && !ManuscriptEscapes::isBlankLine(text) && sceneOf(line) < 0) {
        // Not scene text and not blank: a chapter title (scene separators are blank lines).
        setFormat(0, int(text.size()), chapterTitleFormat());
        return;
    }
    if (!b || text.isEmpty()) {
        return;
    }
    // 6. ✅ SP-175 ([SP-163] Q1): the PENDING pair — shown as revealed hints, dimmed, the caret between them. Drawn last
    // (and on a block with no other markup), so it wins.
    auto drawPending = [&]() {
        if (sceneDoc_ == nullptr || !sceneDoc_->pending()) {
            return;
        }
        const auto& p = *sceneDoc_->pending();
        const int s = std::max(p.start, line.position()), e = std::min(p.end(), line.position() + int(text.size()));
        if (e > s) {
            setFormat(s - line.position(), e - s, dimmedFormat());
        }
    };
    if (!readerShown_.isEmpty()) {
        drawReader(line, text, *b);
        return;
    }
    const Info& in = info(b->text);
    if (in.a.isEmpty() && in.escapes.isEmpty()) {
        drawPending();
        return;
    }
    const MarkdownAnalysis& a = in.a;
    const int off = line.position() - b->start;   // this line, in block coordinates
    const int len = text.size();
    auto local = [&](MarkdownRange r) -> std::optional<std::pair<int, int>> {
        const int s = std::max(r.start, off), e = std::min(r.end, off + len);
        return e > s ? std::optional(std::pair{s - off, e - s}) : std::nullopt;
    };
    const double body = document()->defaultFont().pointSizeF();

    // 1. Fonts: heading level × inline style, in runs.
    auto level = [&](int k) {
        for (const auto& h : a.headings) {
            if (h.line.contains(k)) {
                return h.level;
            }
        }
        return 0;
    };
    for (int k = off; k < off + len;) {
        const int lv = level(k);
        const auto st = a.style(k);
        int j = k + 1;
        while (j < off + len && level(j) == lv && a.style(j) == st) {
            ++j;
        }
        if (lv != 0 || st != 0) {
            QTextCharFormat f;
            f.setFontPointSize(body * headingScale(lv));
            // ✅ [SP-162] live pass (Apple): bold is one real weight step above the text — body bold = Bold,
            // bold inside a heading (already bold) = ExtraBold.
            f.setFontWeight(lv != 0 ? ((st & MarkdownAnalysis::kBold) ? QFont::ExtraBold : QFont::Bold)
                                    : ((st & MarkdownAnalysis::kBold) ? QFont::Bold : QFont::Normal));
            f.setFontItalic((st & MarkdownAnalysis::kItalic) != 0);
            setFormat(k - off, j - k, f);
        }
        k = j;
    }
    // 2. Heading prefixes: hidden, or dimmed on a revealed line.
    for (const auto& h : a.headings) {
        if (const auto p = local(h.prefix)) {
            if (lineRevealed(line.blockNumber())) {
                setFormat(p->first, p->second, dimmedFormat());
            } else {
                hide(p->first, p->second, text);
            }
        }
    }
    // 3. Inline markers: hidden, or dimmed inside a revealed span.
    for (const auto& m : a.markers) {
        const auto r = local(m.range);
        if (!r) {
            continue;
        }
        const MarkdownRange g{b->start + m.range.start, b->start + m.range.end};
        bool shown = false;
        for (const auto& s : revealedSpans_) {
            if (s.start <= g.start && g.end <= s.end) {
                shown = true;
            }
        }
        if (shown) {
            setFormat(r->first, r->second, dimmedFormat());
        } else {
            hide(r->first, r->second, text);
        }
    }
    // 4. Escape backslashes: always hidden.
    for (int e : in.escapes) {
        if (e >= off && e < off + len) {
            hide(e - off, 1, text);
        }
    }
    // 5. List prefixes: visible, dimmed ([SP-163] Q7). ⚠️ No hanging indent — a highlighter cannot set a
    // BLOCK format, and a real block format would be a document edit (SP-166 records the difference).
    for (const auto& li : a.listItems) {
        if (const auto p = local(li.prefix)) {
            setFormat(p->first, p->second, dimmedFormat());
        }
    }
    drawPending();
}

// ── A reader (SP-290 Q4) ─────────────────────────────────────────────────────────────────────────

void ManuscriptPresenter::setReaderText(const ScriviBridge::ReaderText* reader)
{
    readerShown_.clear();
    readerStyle_.clear();
    readerLink_.clear();
    if (reader == nullptr) { return; }
    int length = 0;
    for (const auto& g : reader->segments) { length = std::max(length, g.source + g.length); }
    readerShown_.fill(false, length + 1);   // never empty once set
    readerStyle_.fill(0, length + 1);
    readerLink_.fill(-1, length + 1);
    QVector<int> sourceOf(reader->text.size(), -1);
    for (const auto& g : reader->segments) {
        for (int k = 0; k < g.length; ++k) {
            readerShown_[g.source + k] = true;
            sourceOf[g.drawn + k] = g.source + k;
        }
    }
    const auto each = [&](int drawn, int count, const auto& apply) {
        for (int d = drawn; d < drawn + count && d < sourceOf.size(); ++d) {
            if (sourceOf.at(d) >= 0) { apply(sourceOf.at(d)); }
        }
    };
    for (const auto& st : reader->styles) { each(st.drawn, st.length, [&](int s) { readerStyle_[s] = quint8(st.style); }); }
    for (int i = 0; i < reader->links.size(); ++i) {
        each(reader->links.at(i).drawn, reader->links.at(i).length, [&](int s) { readerLink_[s] = i; });
    }
}

void ManuscriptPresenter::drawReader(const QTextBlock& line, const QString& text, const Block& b)
{
    const MarkdownAnalysis& a = info(b.text).a;
    const int off = line.position() - b.start, len = int(text.size()), at = line.position();
    const double body = document()->defaultFont().pointSizeF();
    int lv = 0;   // the heading this line is (its level holds the whole line)
    for (const auto& h : a.headings) {
        if (h.line.contains(off)) { lv = h.level; }
    }
    const auto shown = [&](int k) { return at + k < readerShown_.size() && readerShown_.at(at + k); };
    const auto style = [&](int k) { return at + k < readerStyle_.size() ? readerStyle_.at(at + k) : quint8(0); };
    const auto link = [&](int k) { return at + k < readerLink_.size() ? readerLink_.at(at + k) : -1; };
    for (int k = 0; k < len;) {
        int j = k + 1;
        while (j < len && shown(j) == shown(k) && style(j) == style(k) && link(j) == link(k)) { ++j; }
        if (!shown(k)) {
            hide(k, j - k, text);
        } else if (lv != 0 || style(k) != 0 || link(k) >= 0) {
            QTextCharFormat f;
            f.setFontPointSize(body * headingScale(lv));
            const bool bold = (style(k) & MarkdownAnalysis::kBold) != 0;
            f.setFontWeight(lv != 0 ? (bold ? QFont::ExtraBold : QFont::Bold) : (bold ? QFont::Bold : QFont::Normal));
            f.setFontItalic((style(k) & MarkdownAnalysis::kItalic) != 0);
            if (link(k) >= 0) {   // Q5: underlined, in the palette's link colour
                f.setFontUnderline(true);
                f.setForeground(QGuiApplication::palette().color(QPalette::Link));
            }
            setFormat(k, j - k, f);
        }
        k = j;
    }
    for (const auto& li : a.listItems) {   // list prefixes: drawn, dimmed, as the manuscript
        const int s = std::max(li.prefix.start - off, 0), e = std::min(li.prefix.end - off, len);
        if (e > s && shown(s)) { setFormat(s, e - s, dimmedFormat()); }
    }
}

// ── Edits ────────────────────────────────────────────────────────────────────────────────────────

void ManuscriptPresenter::rehighlightRange(int from, int to)
{
    const QTextDocument* doc = document();
    QTextBlock first = doc->findBlock(from);
    QTextBlock last = doc->findBlock(to);
    // One line either side: inserting or removing a blank line joins or splits Markdown blocks.
    if (first.previous().isValid()) {
        first = first.previous();
    }
    if (last.next().isValid()) {
        last = last.next();
    }
    // Widen to whole Markdown blocks.
    if (const auto b = blockAt(first.position())) {
        first = doc->findBlock(b->start);
    }
    if (const auto b = blockAt(last.position())) {
        last = doc->findBlock(std::max(b->start, b->end - 1));
    }
    rehighlighting_ = true;
    for (QTextBlock line = first; line.isValid(); line = line.next()) {
        rehighlightBlock(line);
        if (line == last) {
            break;
        }
    }
    // ✅ [SP-183] Book convention: the next block's first-line indent depends on THIS block's kind (made a heading, a blank
    // line removed), so it is drawn again too.
    for (QTextBlock next = last.next(); next.isValid() && sceneOf(next) >= 0; next = next.next()) {
        if (!ManuscriptEscapes::isBlankLine(next.text())) {
            rehighlightBlock(next);
            break;
        }
    }
    rehighlighting_ = false;
}

void ManuscriptPresenter::onContentsChange(int from, int removed, int added)
{
    if (rehighlighting_ || (removed == 0 && added == 0)) {
        return;   // a format-only change (ours, or the highlighter's) — no text moved
    }
    rehighlightRange(from, from + added);
}
