/* Keep the sidebar where the reader put it.
 *
 * `theme.js` ships two behaviours that move the menu under the pointer:
 *
 *   `reset()`   runs on load and on every hash change and ends in
 *               `target[0].scrollIntoView()`. Called on the menu's own column that pins the
 *               current entry to the very top of the menu, so a reader who clicks an entry
 *               near the bottom of a long chapter arrives to find everything above it gone.
 *               Called on the document it also drags the page itself.
 *   `onScroll()` mirrors the document's scroll offset into the menu, so the menu slides while
 *               the reader scrolls the article -- the entry they were reaching for moves away.
 *
 * Both are replaced. The rule this file implements instead:
 *
 *   - the page's scroll never touches the menu;
 *   - the menu keeps the position the reader left it at, across a navigation, so clicking a
 *     link does not move it;
 *   - the current entry is always *visible*, brought into view by the smallest scroll that
 *     does it -- a menu that hides where you are is not calmer, it is just wrong.
 *
 * The file is emitted before `theme.js`, so it waits for `load`: by then the theme's ready
 * handler has installed its handlers, which is what makes them removable by reference.
 */
(function () {
    'use strict';

    var KEY = 'xpert.sidebar.scrollTop';

    function box() {
        return document.querySelector('.wy-side-scroll');
    }

    function remembered() {
        try {
            var saved = window.sessionStorage.getItem(KEY);
            return saved === null ? null : parseInt(saved, 10) || 0;
        } catch (e) {
            return null;  // a reader who blocks storage gets the position the theme picks
        }
    }

    function save() {
        var el = box();
        if (!el) {
            return;
        }
        try {
            window.sessionStorage.setItem(KEY, String(Math.round(el.scrollTop)));
        } catch (e) {
            /* storage is optional: the menu then follows the loaded page's own entry */
        }
    }

    /* Scroll the menu's own box -- never the document -- and only by as much as it takes to
     * bring `current` inside it. A `scrollIntoView` is what the theme already does, and pinning
     * the entry to the top is exactly the jump this replaces. */
    function reveal() {
        var el = box();
        var menu = document.querySelector('.wy-menu-vertical');
        if (!el || !menu) {
            return;
        }
        var current = menu.querySelector('li.current > a') || menu.querySelector('a.current');
        if (!current) {
            return;
        }
        var link = current.getBoundingClientRect();
        var view = el.getBoundingClientRect();
        if (link.top < view.top) {
            el.scrollTop -= view.top - link.top + 8;
        } else if (link.bottom > view.bottom) {
            el.scrollTop += link.bottom - view.bottom + 8;
        }
    }

    window.addEventListener('load', function () {
        var nav = window.SphinxRtdTheme && window.SphinxRtdTheme.Navigation;
        if (!nav) {
            return;
        }
        var themeReset = nav.reset;
        var themeScroll = nav.onScroll;

        // The theme bound these by reference during its ready handler, so replacing the
        // property would leave the original installed; jQuery can drop one handler by
        // reference, which is why it is used here and nowhere else.
        if (window.jQuery) {
            window.jQuery(window).off('hashchange', themeReset);
            window.jQuery(window).off('scroll', themeScroll);
        }

        nav.reset = function () {
            var el = box();
            if (!el) {
                return;
            }
            var was = remembered();
            // A fresh reader starts at the top of the menu, not wherever the theme's own
            // `scrollIntoView()` left it -- that call is what put the current entry at the very
            // top and hid the chapters above it.
            el.scrollTop = was === null ? 0 : was;
            // Either way the reader has to be able to see which page this is. When the position
            // already shows the entry -- the common case, because the reader clicked something
            // that was on screen -- this changes nothing.
            reveal();
        };

        // The menu is its own column with its own scrollbar; the page's offset says nothing
        // about where in that column the reader wants to be.
        nav.onScroll = function () {
            this.winScroll = false;
        };

        // The theme's ready handler already ran the original `reset()`; this undoes it.
        nav.reset();
        window.addEventListener('beforeunload', save);
        window.addEventListener('pagehide', save);

        // A hash change on the same page does not reload, so the theme's handler is gone and
        // this replaces it with the same "keep the position" rule.
        window.addEventListener('hashchange', function () {
            nav.reset();
        });
    });
}());
