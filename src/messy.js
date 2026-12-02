// SPDX-FileCopyrightText: 2026 Tony Ayre <me@tonyayre.net>
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Runs inside the Facebook page in Messy's own isolated JavaScript world
// (Facebook's scripts can't see it). It only reads layout and styles; it never
// sends anything anywhere. Two jobs:
//
//  1. Hide panels around a conversation (chat list, top bar) by tagging them
//     and toggling classes on <html>, and open/close the details card. Facebook's class names are
//     generated, so panels are found by ARIA role and position instead:
//       - chat list:   the [role=navigation] beside [role=main]
//       - details:     not hidden with CSS; Facebook's own ⓘ button is pressed
//                      (the rightmost toggle in the conversation header)
//       - top bar:     [role=banner]; content is offset by --header-height
//
//  2. Report unread conversations: unread rows in the chat list render their
//     text bold (weight >= 600), read rows don't. Works in every language.
(() => {
    if (window.__messy) {
        return;
    }

    const html = document.documentElement;
    const css = `
html.messy-on-messages.messy-hide-topbar [role=banner] { display: none !important; }
html.messy-on-messages.messy-hide-topbar, html.messy-on-messages.messy-hide-topbar body, html.messy-on-messages.messy-hide-topbar body * { --header-height: 0px !important; }
html.messy-in-thread.messy-hide-sidebar:not(.messy-sidebar-fallback):not(.messy-single-pane) [data-messy-pane=sidebar] { display: none !important; }
html.messy-in-thread.messy-hide-sidebar:not(.messy-sidebar-fallback):not(.messy-single-pane) [data-messy-main] {
    position: relative !important; inset: auto !important; transform: none !important;
    visibility: visible !important; pointer-events: auto !important;
    flex: 1 1 auto !important; align-self: stretch !important;
    width: auto !important; min-width: 0 !important; max-width: none !important;
    height: auto !important; min-height: 0 !important; max-height: none !important;
}
[data-messy-lift] { top: var(--messy-top) !important; max-height: var(--messy-max) !important; }
[data-messy-lift] * { --x-maxHeight: var(--messy-max) !important; }
`;

    // closeDetails: close the details card each time a conversation opens
    // (chat windows). The card itself is never hidden with CSS; it's opened
    // and closed with Facebook's own button so the two never disagree.
    let config = { sidebar: false, topbar: false, closeDetails: false };

    function ensureStyle() {
        if (!document.getElementById('messy-style')) {
            const style = document.createElement('style');
            style.id = 'messy-style';
            style.textContent = css;
            (document.head || html).appendChild(style);
        }
    }

    // ---- panels -----------------------------------------------------------

    // The open conversation: [role=main], its message box, and the column
    // holding the messages (the box's first ancestor most of the window tall).
    function thread() {
        const main = document.querySelector('[role=main]');
        const composer = main && main.querySelector('[contenteditable=true][role=textbox]');
        if (!composer) {
            return null;
        }
        let column = composer;
        while (column && column !== main && column.getBoundingClientRect().height < innerHeight * 0.6) {
            column = column.parentElement;
        }
        return { main, composer, column: column === main ? null : column };
    }

    // Facebook's details (ⓘ) button: the rightmost toggle ([aria-expanded]) in
    // the conversation header, i.e. the topmost row of toggles above the
    // messages column (or in its first, short child) and within its width.
    // Taking the topmost row matters: strips between the header and the
    // messages (pinned messages and the like) can have toggles too.
    function detailsButton() {
        const t = thread();
        if (!t || !t.column) {
            return null;
        }
        const c = t.column.getBoundingClientRect();
        const m = t.main.getBoundingClientRect();
        const first = t.column.firstElementChild;
        const firstIsHeader = first && first.getBoundingClientRect().height < 150 && first.getBoundingClientRect().top <= c.top + 2;
        const candidates = [];
        for (const b of t.main.querySelectorAll('[aria-expanded]')) {
            const r = b.getBoundingClientRect();
            if (r.width === 0 || r.left < c.left - 2 || r.right > c.right + 2) {
                continue;
            }
            const above = r.bottom <= c.top + 2 && r.top >= m.top - 2;
            const inHeader = firstIsHeader && first.contains(b);
            if (above || inHeader) {
                candidates.push({ b, r });
            }
        }
        if (!candidates.length) {
            return null;
        }
        const topRow = Math.min(...candidates.map(x => x.r.top));
        let best = null;
        for (const x of candidates) {
            if (x.r.top <= topRow + 12 && (!best || x.r.left > best.r.left)) {
                best = x;
            }
        }
        return best.b;
    }

    // Only Messenger pages have the top bar in [role=banner]; elsewhere (the
    // sign-in page, account settings) the banner is real content.
    function markPage() {
        html.classList.toggle('messy-on-messages', location.pathname.startsWith('/messages'));
    }

    let closedFor = null;
    let fallbackSize = null;
    let singlePane = false;
    let singlePaneKey = null;

    // Facebook's own layout at this width, measured with Messy's hiding
    // switched off for an instant (nothing is painted in between).
    function isSinglePane(main, side) {
        const saved = html.className;
        html.classList.remove('messy-hide-sidebar', 'messy-sidebar-fallback', 'messy-single-pane');
        const parked = el => {
            if (!el) {
                return false;
            }
            const cs = getComputedStyle(el);
            return cs.visibility === 'hidden' || (cs.position === 'absolute' && el.getBoundingClientRect().width < 2);
        };
        const result = parked(main) || parked(side);
        html.className = saved;
        return result;
    }
    addEventListener('resize', () => {
        singlePaneKey = null;
        if (html.classList.contains('messy-sidebar-fallback')) {
            html.classList.remove('messy-sidebar-fallback');
            fallbackSize = null;
        }
        scheduleClassify();
    });
    function classify() {
        markPage();
        const t = thread();
        html.classList.toggle('messy-in-thread', !!t);
        if (!t) {
            return;
        }
        const side = t.main.parentElement && t.main.parentElement.querySelector(':scope > [role=navigation]');
        if (side && side.dataset.messyPane !== 'sidebar') {
            side.dataset.messyPane = 'sidebar';
        }
        // In narrow windows Facebook switches to a one-pane layout: it shows
        // either the chat list or the conversation, parking the other one
        // off-screen (position: absolute, visibility: hidden, 0 px wide), and
        // it only renders the pane it shows. Messy then leaves the layout to
        // Facebook (chat windows open their conversation the way a click in
        // the list would, which makes Facebook show it). Checked again
        // whenever the width or the conversation changes.
        const key = innerWidth + '|' + location.pathname;
        if (key !== singlePaneKey) {
            singlePaneKey = key;
            singlePane = isSinglePane(t.main, side);
            html.classList.toggle('messy-single-pane', singlePane);
        }
        // In the two-pane layout, hiding the chat list leaves the conversation
        // to stretch over its place (CSS above).
        if (t.main.dataset.messyMain === undefined) {
            t.main.dataset.messyMain = '';
        }
        if (config.sidebar && !singlePane && t.main.inert && !html.classList.contains('messy-sidebar-fallback')) {
            t.main.inert = false; // a parked pane may also be made non-interactive
        }
        // Safety net: if the conversation is still collapsed, show the chat
        // list again rather than leave the window blank. Re-tried whenever
        // the window is resized.
        if (config.sidebar && !singlePane && !html.classList.contains('messy-sidebar-fallback')) {
            const r = t.main.getBoundingClientRect();
            if (r.width < 120 || r.height < 120) {
                html.classList.add('messy-sidebar-fallback');
                fallbackSize = [Math.round(r.width), Math.round(r.height)];
            }
        }
        if (config.closeDetails && closedFor !== location.pathname) {
            const button = detailsButton();
            if (button) {
                closedFor = location.pathname;
                if (button.getAttribute('aria-expanded') === 'true') {
                    button.click();
                }
            }
        }
    }

    // Re-check after Facebook re-renders, at most every 250 ms, and only while
    // there is something to do.
    let layoutObserver = null;
    let pending = false;
    let last = 0;
    function scheduleClassify() {
        if (pending) {
            return;
        }
        const wait = Math.max(0, 250 - (performance.now() - last));
        pending = true;
        setTimeout(() => {
            pending = false;
            last = performance.now();
            classify();
        }, wait);
    }

    function applyConfig() {
        ensureStyle();
        markPage();
        html.classList.toggle('messy-hide-topbar', !!config.topbar);
        html.classList.toggle('messy-hide-sidebar', !!config.sidebar);

        const needLayout = config.sidebar || config.closeDetails;
        if (needLayout && !layoutObserver && document.body) {
            layoutObserver = new MutationObserver(scheduleClassify);
            layoutObserver.observe(document.body, { childList: true, subtree: true });
            classify();
        } else if (!needLayout && layoutObserver) {
            layoutObserver.disconnect();
            layoutObserver = null;
        }
    }

    // ---- popovers ----------------------------------------------------------

    // Facebook's pickers (GIF, emoji, stickers) and menus are layers placed
    // beside the button that opened them, and Facebook doesn't always place
    // them well in a narrow window such as a docked chat:
    //  - It can put a picker below its button, in the strip at the bottom of
    //    the window, and shrink it to fit there (the GIF picker ends up a
    //    search box and one row of GIFs) though there's plenty of room above.
    //    Such a layer is given back its full height, growing upwards to sit
    //    above the button (see liftSqueezed).
    //  - It can leave a layer partly outside the window. That one is moved
    //    back in with the CSS `translate` property, which adds to Facebook's
    //    own positioning (top/left/transform) without replacing it.
    const popoverSelector = '[role=dialog], [role=menu], [role=listbox]';
    const margin = 4;

    function popoverLayer(el) {
        for (let n = el, i = 0; n && n !== document.body && i < 8; n = n.parentElement, i++) {
            const pos = getComputedStyle(n).position;
            if (pos === 'absolute' || pos === 'fixed') {
                return n;
            }
        }
        return null;
    }

    // A picker Facebook squeezed into the strip below its button: its inline
    // max-height is less than its content needs. Its top and height are
    // overridden through the [data-messy-lift] rule above, which outranks the
    // inline styles Facebook keeps rewriting, so that it sits above the
    // button at full height. Once lifted it stays lifted: Facebook moves the
    // layer around in response, so its position says nothing afterwards.
    function liftSqueezed(layer) {
        const lifted = layer.hasAttribute('data-messy-lift');
        const limit = parseFloat(layer.style.maxHeight);
        if (!lifted && !(limit < innerHeight / 3)) {
            return;
        }
        // The button that opened it: an open toggle in the lower half of the
        // window, below or under the layer (composer buttons).
        const box = layer.getBoundingClientRect();
        let bottom = Infinity;
        for (const b of document.querySelectorAll('[aria-expanded=true]')) {
            const r = b.getBoundingClientRect();
            if (r.width > 0 && r.top > innerHeight / 2 && r.left < box.right && r.right > box.left) {
                bottom = Math.min(bottom, r.top - margin);
            }
        }
        if (bottom === Infinity) {
            return;
        }
        // Its natural height, with the limit lifted (not painted).
        const origin = box.top - (parseFloat(getComputedStyle(layer).top) || 0);
        layer.style.setProperty('--messy-max', 'none');
        layer.setAttribute('data-messy-lift', '');
        const natural = layer.getBoundingClientRect().height;
        if (!lifted && natural <= limit + 4) {
            layer.removeAttribute('data-messy-lift');
            layer.style.removeProperty('--messy-max');
            return;
        }
        const height = Math.min(natural, bottom - margin);
        layer.style.setProperty('--messy-top', `${Math.round(bottom - height - origin)}px`);
        layer.style.setProperty('--messy-max', `${Math.round(height)}px`);
    }

    // How far to move a span [start, end] to bring it inside [0, size].
    // Something too big to fit keeps its start in view.
    function shiftInto(start, end, size) {
        if (start >= 0 && end <= size) {
            return 0;
        }
        if (end - start > size - 2 * margin) {
            return margin - start;
        }
        if (end > size - margin) {
            return size - margin - end;
        }
        if (start < margin) {
            return margin - start;
        }
        return 0;
    }

    function fitPopovers() {
        const seen = new Set();
        for (const el of document.querySelectorAll(popoverSelector)) {
            const layer = popoverLayer(el);
            if (!layer || seen.has(layer)) {
                continue;
            }
            seen.add(layer);
            liftSqueezed(layer);
            watchSize(layer);
            watchSize(el);
            // The layer can be smaller than the panel inside it (content
            // overflowing a zero-height wrapper), so measure both.
            const a = layer.getBoundingClientRect();
            const b = el.getBoundingClientRect();
            const r = {
                left: Math.min(a.left, b.left),
                top: Math.min(a.top, b.top),
                width: Math.max(a.right, b.right) - Math.min(a.left, b.left),
                height: Math.max(a.bottom, b.bottom) - Math.min(a.top, b.top),
            };
            if (b.width === 0 || b.height === 0) {
                continue;
            }
            // Where Facebook put it, without Messy's earlier nudge.
            const dx0 = parseFloat(layer.dataset.messyDx || '0');
            const dy0 = parseFloat(layer.dataset.messyDy || '0');
            const left = r.left - dx0;
            const top = r.top - dy0;
            const dx = Math.round(shiftInto(left, left + r.width, innerWidth));
            const dy = Math.round(shiftInto(top, top + r.height, innerHeight));
            if (dx === dx0 && dy === dy0) {
                continue;
            }
            if (dx === 0 && dy === 0) {
                layer.style.removeProperty('translate');
                delete layer.dataset.messyDx;
                delete layer.dataset.messyDy;
            } else {
                layer.style.setProperty('translate', `${dx}px ${dy}px`, 'important');
                layer.dataset.messyDx = dx;
                layer.dataset.messyDy = dy;
            }
        }
    }

    // A picker keeps growing after it opens, as its GIFs and stickers load,
    // without the page structure changing; watch its size too.
    const sized = new WeakSet();
    let sizeObserver = null;
    function watchSize(el) {
        if (sized.has(el) || typeof ResizeObserver === 'undefined') {
            return;
        }
        sized.add(el);
        sizeObserver = sizeObserver || new ResizeObserver(scheduleFit);
        sizeObserver.observe(el);
    }

    // Checked on the next frame after the page changes, and once more a
    // moment later for layers Facebook positions or animates after adding.
    let fitFrame = 0;
    let fitTimer = 0;
    function scheduleFit() {
        if (!fitFrame) {
            fitFrame = requestAnimationFrame(() => {
                fitFrame = 0;
                fitPopovers();
            });
        }
        if (!fitTimer) {
            fitTimer = setTimeout(() => {
                fitTimer = 0;
                fitPopovers();
            }, 300);
        }
    }
    function watchPopovers() {
        new MutationObserver(scheduleFit).observe(document.body, { childList: true, subtree: true });
        addEventListener('resize', scheduleFit);
    }
    if (document.body) {
        watchPopovers();
    } else {
        document.addEventListener('DOMContentLoaded', watchPopovers, { once: true });
    }

    // ---- unread conversations ---------------------------------------------

    let grid = null;
    let gridObserver = null;
    let unread = [];
    // Set by the observer, cleared by the next state() poll: the list
    // changes constantly (timestamps, typing, presence), so it is read at
    // most once per poll rather than on every change.
    let unreadStale = true;

    function hasOwnText(el) {
        for (const n of el.childNodes) {
            if (n.nodeType === 3 && n.textContent.trim()) {
                return true;
            }
        }
        return false;
    }

    function computeUnread() {
        const result = [];
        if (grid) {
            for (const row of grid.querySelectorAll('[role=row]')) {
                const link = row.querySelector('a[href*="/t/"]');
                if (!link) {
                    continue;
                }
                for (const el of row.querySelectorAll('span, div')) {
                    if (hasOwnText(el) && parseInt(getComputedStyle(el).fontWeight, 10) >= 600) {
                        result.push(new URL(link.href, location.href).pathname);
                        break;
                    }
                }
            }
        }
        unread = result;
        unreadStale = false;
    }

    function watchGrid() {
        const current = document.querySelector('[role=navigation] [role=grid]');
        if (current === grid) {
            return;
        }
        if (gridObserver) {
            gridObserver.disconnect();
            gridObserver = null;
        }
        grid = current;
        unreadStale = true;
        if (grid) {
            // Read state shows up as class changes on the row's text.
            gridObserver = new MutationObserver(() => {
                unreadStale = true;
            });
            gridObserver.observe(grid, { childList: true, subtree: true, characterData: true, attributes: true, attributeFilter: ['class'] });
        }
    }

    // ---- API used by Messy ------------------------------------------------

    window.__messy = {
        configure(c) {
            config = Object.assign(config, c);
            if (document.body) {
                applyConfig();
            } else {
                document.addEventListener('DOMContentLoaded', applyConfig, { once: true });
            }
            return true;
        },
        // Cheap: returns cached results; Messy polls this.
        state() {
            watchGrid();
            if (unreadStale) {
                computeUnread();
            }
            markPage();
            return {
                listed: !!grid,
                unread: unread,
                inThread: !!thread(),
                details: (() => {
                    const b = detailsButton();
                    return b ? b.getAttribute('aria-expanded') === 'true' : null;
                })(),
                path: location.pathname,
            };
        },
        // Structure-only snapshot for "Save Diagnostics Report": roles, sizes,
        // visibility and Messy's own state. No text, names or ids.
        diagnostics() {
            const R = el => {
                const r = el.getBoundingClientRect();
                return `[${Math.round(r.left)},${Math.round(r.top)} ${Math.round(r.width)}x${Math.round(r.height)}]`;
            };
            const describe = el => `${el.tagName.toLowerCase()}${el.getAttribute('role') ? '[role=' + el.getAttribute('role') + ']' : ''} ${R(el)} display=${getComputedStyle(el).display}`;
            const t = thread();
            const button = detailsButton();
            const centre = document.elementsFromPoint(innerWidth / 2, innerHeight / 2).slice(0, 8).map(describe);
            return {
                path: location.pathname.replace(/\d+/g, '#'),
                host: location.host,
                readyState: document.readyState,
                visibility: document.visibilityState,
                viewport: [innerWidth, innerHeight],
                messyClasses: html.className.split(' ').filter(c => c.startsWith('messy')),
                config: config,
                landmarks: [...document.querySelectorAll('[role=banner],[role=navigation],[role=main],[role=dialog],[role=alertdialog],[role=grid],[role=region],[contenteditable=true]')].map(describe),
                messyHidden: [...document.querySelectorAll('[data-messy-pane]')].map(el => el.dataset.messyPane + ' ' + describe(el)),
                inThread: !!t,
                column: t && t.column ? describe(t.column) : null,
                detailsButton: button ? describe(button) + ' expanded=' + button.getAttribute('aria-expanded') : null,
                atCentre: centre,
                bodyTextLength: (document.body && document.body.innerText || '').length,
                singlePane: singlePane,
                sidebarFallback: fallbackSize ? 'conversation was collapsed to ' + fallbackSize.join('x') + '; chat list shown again' : null,
                // Layout styles of the conversation area and its ancestors,
                // for working out how Facebook sizes it at this width.
                mainChain: (() => {
                    const out = [];
                    let el = document.querySelector('[role=main]');
                    for (let i = 0; el && i < 5; i++, el = el.parentElement) {
                        const cs = getComputedStyle(el);
                        out.push(describe(el) + ` dir=${cs.flexDirection} flex=${cs.flex} w=${cs.width} minW=${cs.minWidth} maxW=${cs.maxWidth} h=${cs.height} alignSelf=${cs.alignSelf} alignItems=${cs.alignItems} pos=${cs.position} vis=${cs.visibility} kids=${el.children.length}`);
                    }
                    return out;
                })(),
                // What Facebook does on its own at this width: Messy's hiding is
                // switched off, everything measured, and switched back on within
                // the same frame (nothing is painted in between).
                facebookNative: (() => {
                    const saved = html.className;
                    html.classList.remove('messy-hide-sidebar', 'messy-hide-topbar', 'messy-sidebar-fallback');
                    const measure = el => {
                        if (!el) {
                            return null;
                        }
                        const cs = getComputedStyle(el);
                        return describe(el) + ` dir=${cs.flexDirection} flex=${cs.flex} w=${cs.width} minW=${cs.minWidth} maxW=${cs.maxWidth} h=${cs.height} pos=${cs.position} overflow=${cs.overflow} transform=${cs.transform}`;
                    };
                    const main = document.querySelector('[role=main]');
                    const side = main && main.parentElement && main.parentElement.querySelector(':scope > [role=navigation]');
                    const result = {
                        main: measure(main),
                        chatList: measure(side),
                        mainParent: measure(main && main.parentElement),
                        mainChildren: main ? [...main.children].map(measure) : [],
                        mainGrandchildren: main ? [...main.querySelectorAll(':scope > * > *')].slice(0, 6).map(measure) : [],
                        composer: measure(main && main.querySelector('[contenteditable=true][role=textbox]')),
                        backButtonish: main ? [...main.querySelectorAll('[role=button],a')].filter(b => b.getBoundingClientRect().width > 0).length : 0,
                    };
                    html.className = saved;
                    return result;
                })(),
                mainParentChildren: (() => {
                    const m = document.querySelector('[role=main]');
                    return m && m.parentElement ? [...m.parentElement.children].map(c => describe(c) + (c === m ? ' <main>' : '')) : [];
                })(),
                unreadCount: unread.length,
            };
        },
        // Opens or closes the details card with Facebook's own button.
        setDetails(open) {
            const b = detailsButton();
            if (!b) {
                return false;
            }
            if ((b.getAttribute('aria-expanded') === 'true') !== !!open) {
                b.click();
            }
            return true;
        },
        // Switch conversation the way a click in the chat list would.
        // With scroll, an entry that isn't drawn yet is looked for further
        // down: the list is scrolled one screen, loading older chats, for the
        // caller to try again.
        openThread(path, scroll) {
            const norm = p => (p.endsWith('/') ? p : p + '/');
            for (const a of document.querySelectorAll('[role=navigation] a[href*="/t/"]')) {
                if (norm(new URL(a.href, location.href).pathname) === norm(path)) {
                    a.click();
                    return true;
                }
            }
            if (scroll) {
                const grid = document.querySelector('[role=navigation] [role=grid]');
                for (let el = grid; el && el !== document.body; el = el.parentElement) {
                    const oy = getComputedStyle(el).overflowY;
                    if ((oy === 'auto' || oy === 'scroll') && el.scrollHeight > el.clientHeight + 4) {
                        el.scrollTop += el.clientHeight;
                        break;
                    }
                }
            }
            return false;
        },
        // The open conversation's name, from the heading that labels it.
        chatName() {
            const region = document.querySelector('[role=main] [role=region][aria-labelledby]');
            const heading = region && document.getElementById(region.getAttribute('aria-labelledby'));
            const text = heading && heading.textContent.trim();
            return text || document.title.replace(/^\(\d+\)\s*/, '');
        },
    };
})();
