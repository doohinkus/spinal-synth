/* SPDX-License-Identifier: MPL-2.0
 * The site's adaptive nav (Modern Web Guidance's navbar pattern): the .site-menu list is inline
 * when the row fits the header, and the popover Menu button (popover="auto", anchor-positioned)
 * when it does not. Without this script the Menu button and the popover still work, and without
 * the popover API the list stays inline (the last rule of theme.css's fallback is the normal flow).
 * Included by every page with a .site-top header; tools/make_site.py copies it to the site root. */
(function () {
  "use strict";
  var top = document.querySelector(".site-top");
  var menu = top && top.querySelector(".site-menu");
  var btn = top && top.querySelector(".menu-button");
  if (!top || !menu || !btn) return;
  var lastW = -1, busy = false;
  function fit() {
    if (busy) return;
    busy = true;
    var w = top.getBoundingClientRect().width;
    if (!top.classList.contains("is-wide") && w <= lastW) { busy = false; return; }
    lastW = w;
    var open = menu.matches(":popover-open");
    top.classList.add("is-measuring", "is-wide");
    menu.removeAttribute("popover");
    var wide = top.scrollWidth <= top.clientWidth;
    top.classList.remove("is-measuring", "is-wide");
    if (wide) {
      top.classList.add("is-wide");
      btn.hidden = true;
      if (open) menu.hidePopover();
    } else {
      menu.setAttribute("popover", "auto");
      btn.hidden = false;
      if (open) menu.showPopover();
    }
    busy = false;
  }
  new ResizeObserver(fit).observe(top);
  new ResizeObserver(fit).observe(menu);
  if (document.fonts && document.fonts.ready) document.fonts.ready.then(fit);
  fit();
})();
