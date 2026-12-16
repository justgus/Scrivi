// The Arcade's EPUB Reader script, shared by the Mac (WKWebView) and Linux (Qt WebEngine): EP-064 S5 (SP-271, T-0818),
// moved here whole by EP-069 S5 (SP-288 Q3, T-0873). It runs in the Reader's own world; the book's own scripts never run.
// Pagination with CSS columns (two when wider than tall, I-0400), fixed layout scaled to fit (C-03), the place, find, and
// SP-272's marks. A change here changes both platforms' Readers.
window.inkwyn = {
  // The host replaces this: WebKit's message handler on the Mac; on Linux nothing — the host asks `selectionInfo()` (SP-289).
  post(body) {},
  style: null,
  sheet() {
    if (!this.style) { this.style = document.createElement('style'); (document.head || document.documentElement).appendChild(this.style); }
    return this.style;
  },
  layout(scale, dark, fixed) {
    const W = window.innerWidth, H = window.innerHeight;
    if (fixed) {
      let vw = W, vh = H;
      const m = document.querySelector('meta[name=viewport]');
      if (m) {
        const w = /width\s*=\s*(\d+)/.exec(m.content), h = /height\s*=\s*(\d+)/.exec(m.content);
        if (w) vw = +w[1]; if (h) vh = +h[1];
      }
      const s = Math.min(W / vw, H / vh);
      this.sheet().textContent = `html{overflow:hidden!important;width:${vw}px!important;height:${vh}px!important;` +
        `transform-origin:0 0;transform:translate(${(W - vw * s) / 2}px,${(H - vh * s) / 2}px) scale(${s});}`;
      return 1;
    }
    // SP-271 live pass: wider than tall, a page is two columns. Either way a column and its gap step W / n, so a page is W.
    const px = Math.round(Math.max(24, W * 0.06)), py = 40, n = W > H ? 2 : 1;
    // A cover drawn as an SVG told not to keep its proportions (`none`) would stretch to the page's shape.
    for (const e of document.querySelectorAll('svg[preserveAspectRatio], image[preserveAspectRatio]'))
      if (/none/.test(e.getAttribute('preserveAspectRatio'))) e.setAttribute('preserveAspectRatio', 'xMidYMid meet');
    this.sheet().textContent =
      `:root{box-sizing:border-box!important;height:${H}px!important;max-height:${H}px!important;margin:0!important;` +
      `padding:${py}px ${px}px!important;column-width:${W / n - 2 * px}px!important;column-gap:${2 * px}px!important;` +
      `column-fill:auto!important;overflow:hidden!important;font-size:${scale * 100}%!important;}` +
      `body{margin:0!important;padding:0!important;max-width:none!important;}` +
      `img,svg,video{max-width:100%!important;max-height:${H - 2 * py}px!important;object-fit:contain!important;break-inside:avoid;}` +
      (dark ? `:root{background:#1e1e1e!important;color:#e6e6e6!important}body{background:transparent!important;color:inherit!important}a{color:#8ab4f8!important}` : ``);
    return Math.max(1, Math.round(document.scrollingElement.scrollWidth / W));
  },
  go(p) { document.scrollingElement.scrollLeft = p * window.innerWidth; },
  pageOf(rect) { return Math.max(0, Math.floor((rect.left + document.scrollingElement.scrollLeft + 1) / window.innerWidth)); },
  fragmentPage(id) { const e = document.getElementById(id); return e ? this.pageOf(e.getBoundingClientRect()) : 0; },
  matches(q) {
    q = q.toLocaleLowerCase();
    const out = [], w = document.createTreeWalker(document.body || document.documentElement, NodeFilter.SHOW_TEXT);
    for (let n = w.nextNode(); n; n = w.nextNode()) {
      const t = n.data.toLocaleLowerCase();
      for (let i = t.indexOf(q); i >= 0; i = t.indexOf(q, i + q.length)) {
        const r = document.createRange(); r.setStart(n, i); r.setEnd(n, i + q.length); out.push(r);
      }
    }
    return out;
  },
  matchPages(q) { return this.matches(q).map(r => this.pageOf(r.getBoundingClientRect())); },
  select(q, n) {
    const r = this.matches(q)[n];
    if (!r) return -1;
    const s = getSelection(); s.removeAllRanges(); s.addRange(r);
    return this.pageOf(r.getBoundingClientRect());
  },
  // SP-272 Q4: EPUB CFIs within this chapter — even steps for elements, odd for the text between them, `:offset` in text.
  steps(node, offset) {
    const out = [];
    if (node.nodeType === 3) {
      let k = 0, chars = 0, c = node.parentNode.firstChild;
      for (; c && c !== node; c = c.nextSibling) {
        if (c.nodeType === 1) { k++; chars = 0; } else if (c.nodeType === 3) chars += c.data.length;
      }
      out.push(`/${2 * k + 1}:${chars + offset}`);
      node = node.parentNode;
    } else {   // a boundary between children: the child after it, or the end
      const c = node.childNodes[offset];
      if (c && c.nodeType === 3) return this.steps(c, 0);
      if (c && c.nodeType === 1) node = c;
      else out.push(`/${2 * Array.from(node.childNodes).filter(x => x.nodeType === 1).length + 1}:0`);
    }
    while (node && node !== document.documentElement && node.parentNode) {
      const i = Array.from(node.parentNode.children).indexOf(node);
      out.unshift(`/${2 * (i + 1)}`);
      node = node.parentNode;
    }
    return out;
  },
  cfi(spine, r) {
    const a = this.steps(r.startContainer, r.startOffset);
    if (r.collapsed) return `epubcfi(${spine}!${a.join('')})`;
    const b = this.steps(r.endContainer, r.endOffset);
    let n = 0;
    while (n < a.length - 1 && n < b.length - 1 && a[n] === b[n]) n++;
    return `epubcfi(${spine}!${a.slice(0, n).join('')},${a.slice(n).join('')},${b.slice(n).join('')})`;
  },
  resolve(path) {
    let node = document.documentElement, offset = 0;
    for (const m of path.matchAll(/\/(\d+)(?::(\d+))?/g)) {
      const step = +m[1];
      if (step % 2 === 0) {
        const e = node.children[step / 2 - 1];
        if (!e) return null;
        node = e;
      } else {   // the text between elements: walk its nodes to the offset
        const k = (step - 1) / 2;
        let left = +(m[2] || 0), seen = 0, c = node.firstChild, last = null;
        for (; c; c = c.nextSibling) {
          if (c.nodeType === 1) { seen++; if (seen > k) break; continue; }
          if (seen === k && c.nodeType === 3) {
            last = c;
            if (left <= c.data.length) return [c, left];
            left -= c.data.length;
          }
        }
        return last ? [last, last.data.length] : [node, Math.min(k, node.childNodes.length)];
      }
    }
    return [node, offset];
  },
  rangeFor(cfi) {
    const m = /^epubcfi\(([^!]*)!(.*)\)$/.exec(cfi || '');
    if (!m) return null;
    const parts = m[2].split(',');
    const r = document.createRange();
    try {
      const a = this.resolve(parts[0] + (parts[1] || '')), b = parts.length > 2 ? this.resolve(parts[0] + parts[2]) : a;
      if (!a || !b) return null;
      r.setStart(a[0], a[1]); r.setEnd(b[0], b[1]);
    } catch (e) { return null; }
    return r;
  },
  pageOfCfi(cfi) { const r = this.rangeFor(cfi); return r ? this.pageOf(r.getClientRects()[0] || r.getBoundingClientRect()) : -1; },
  // A popover points at the first line on this page — a whole range's box spans lines and the column gap.
  box(r) {
    const W = window.innerWidth, b = Array.from(r.getClientRects()).find(b => b.right > 0 && b.left < W && b.width > 0) || r.getBoundingClientRect();
    return [b.left, b.top, b.width, b.height];
  },
  // The selection, told to the Reader as it changes, so its menus are ready when they open.
  spine: '',
  selectionInfo() {
    const s = getSelection();
    if (!s.rangeCount || s.isCollapsed || !s.toString().trim()) return null;
    const r = s.getRangeAt(0);
    return { cfi: this.cfi(this.spine, r), text: s.toString(), box: this.box(r), page: this.pageOf(r.getBoundingClientRect()) };
  },
  watch(spine) {
    this.spine = spine;
    if (this.watching) return;
    this.watching = true;
    document.addEventListener('selectionchange', () => {
      this.post(this.selectionInfo());
    });
  },
  firstVisibleCfi() {
    const W = window.innerWidth, w = document.createTreeWalker(document.body || document.documentElement, NodeFilter.SHOW_TEXT);
    for (let n = w.nextNode(); n; n = w.nextNode()) {
      if (!n.data.trim()) continue;
      const r = document.createRange(); r.selectNodeContents(n);
      const b = r.getClientRects()[0];
      if (b && b.right > 0 && b.left < W) { r.collapse(true); return this.cfi(this.spine, r); }
    }
    return null;
  },
  // Q7: CSS Custom Highlights, one per kind and one for marks with notes — drawn, never written into the book.
  // SP-289 Q4: where the engine has none (Chromium before 105: Qt 6.4's WebEngine), boxes over each range instead, in a layer
  // after <body> (so no CFI into the book moves), click-through; each item's `fill` is its colour. The Mac never takes it.
  marks: [],
  drawMarks(list, css) {
    this.marks = [];
    const native = !!(window.CSS && CSS.highlights && window.Highlight);
    if (native) CSS.highlights.clear();
    const byKind = {}, noted = [];
    for (const m of list) {
      const r = this.rangeFor(m.cfi);
      if (!r) continue;
      this.marks.push({ id: m.id, r, fill: m.fill, noted: m.noted });
      (byKind[m.kind] = byKind[m.kind] || []).push(r);
      if (m.noted) noted.push(r);
    }
    if (!native) { this.drawBoxes(); return; }
    for (const k in byKind) CSS.highlights.set('inkwyn-' + k, new Highlight(...byKind[k]));
    if (noted.length) CSS.highlights.set('inkwyn-noted', new Highlight(...noted));
    if (!this.markStyle) { this.markStyle = document.createElement('style'); (document.head || document.documentElement).appendChild(this.markStyle); }
    this.markStyle.textContent = css;
  },
  // The fallback's boxes, in the document's own coordinates so turning a page moves them with the text. Laid out again
  // after every layout (the host calls drawMarks then).
  drawBoxes() {
    if (this.boxes) this.boxes.remove();
    this.boxes = null;
    if (!this.marks.length) return;
    const layer = document.createElement('div'), se = document.scrollingElement;
    layer.setAttribute('aria-hidden', 'true');
    layer.style.cssText = 'position:absolute;left:0;top:0;width:0;height:0;pointer-events:none;z-index:2147483647;';
    for (const m of this.marks) {
      for (const b of m.r.getClientRects()) {
        if (!b.width || !b.height) continue;
        const d = document.createElement('div');
        d.style.cssText = `position:absolute;left:${b.left + se.scrollLeft}px;top:${b.top + se.scrollTop}px;width:${b.width}px;` +
          `height:${b.height}px;background:${m.fill || 'rgba(255,204,0,0.38)'};mix-blend-mode:multiply;` +
          (m.noted ? 'border-bottom:1.5px dotted currentColor;' : '');
        layer.appendChild(d);
      }
    }
    document.documentElement.appendChild(layer);
    this.boxes = layer;
  },
  marksAt(x, y) {
    const c = document.caretRangeFromPoint(x, y);
    if (!c) return null;
    const hits = this.marks.filter(m => m.r.isPointInRange(c.startContainer, c.startOffset));
    return hits.length ? { ids: hits.map(h => h.id) } : null;
  },
  clearSelection() { getSelection().removeAllRanges(); },
  // SP-291 (I-0423): a note — a link the book marks as one (EPUB 3 `noteref`, ARIA `doc-noteref`), or one set in superscript,
  // as Calibre's viewer also takes it — is shown in a popup, not followed. A link inside the book only.
  isNote(a) {
    const kind = `${a.getAttributeNS('http://www.idpf.org/2007/ops', 'type') || ''} ${a.getAttribute('epub:type') || ''} ${a.getAttribute('role') || ''}`;
    if (/\b(doc-)?noteref\b/.test(kind)) return true;
    for (let e = a, n = 0; e && n < 3; e = e.parentElement, n++) {
      if (e.localName === 'sup' || getComputedStyle(e).verticalAlign === 'super') return true;
    }
    return false;
  }
};
// The note's link becomes a request the host reads in its link check (no other channel reaches Linux's host): the link with
// `?inkwyn-note=<x>,<y>`, where x, y is below the link in the view's coordinates. (Chromium drops a navigation to a scheme
// of our own before the host sees it; the book's own file address always reaches it.)
document.addEventListener('click', e => {
  const a = e.target instanceof Element ? e.target.closest('a[href]') : null;
  if (!a || new URL(a.href).protocol !== location.protocol || !inkwyn.isNote(a)) return;
  e.preventDefault();
  e.stopPropagation();
  const r = a.getBoundingClientRect();
  const u = new URL(a.href);
  u.search = `inkwyn-note=${Math.round(r.left + r.width / 2)},${Math.round(r.bottom)}`;
  location.href = u.href;
}, true);
