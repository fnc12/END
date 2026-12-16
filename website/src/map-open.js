/* endrts.com: what a map page's OPEN IN YOUR GAME button does when END is not installed.
 *
 * The button is an endrts://map/<owner>/<map> link. A browser that knows no program for endrts:// does nothing at
 * all, so the visitor sees no answer. After a click the page waits WAIT_MS: when END (or the browser's "Open END?"
 * question) took the page away, the window lost its focus or the page got hidden; when neither happened, the notice
 * [data-open-fallback] under the button is shown ("Nothing opened? Install END first", a link to the download page).
 *
 * No inline scripts, styles or handlers (the site's Content-Security-Policy). Tests: website/tests/map_open.test.js
 * (node --test website/tests/map_open.test.js).
 */
(function () {
	"use strict";

	var WAIT_MS = 2000;

	// Whether to show the notice once the wait is over: nothing took the page away and it is still shown.
	function shouldShowNotice(left, visibilityState) {
		return !left && visibilityState !== "hidden";
	}

	// Watches one click of the button: calls show() after waitMs unless the page was left meanwhile.
	function watchClick(window, document, show, waitMs) {
		var left = false;
		function leave() {
			left = true;
		}
		function visibility() {
			if (document.visibilityState === "hidden") {
				left = true;
			}
		}
		window.addEventListener("blur", leave);
		window.addEventListener("pagehide", leave);
		document.addEventListener("visibilitychange", visibility);
		window.setTimeout(function () {
			window.removeEventListener("blur", leave);
			window.removeEventListener("pagehide", leave);
			document.removeEventListener("visibilitychange", visibility);
			if (shouldShowNotice(left, document.visibilityState)) {
				show();
			}
		}, waitMs);
	}

	function start(window, document) {
		var buttons = document.querySelectorAll("a.open-game");
		for (var index = 0; index < buttons.length; index++) {
			var notice = buttons[index].parentNode && buttons[index].parentNode.querySelector("[data-open-fallback]");
			if (!notice) {
				continue;
			}
			buttons[index].addEventListener("click", function (notice) {
				return function () {
					watchClick(window, document, function () {
						notice.hidden = false;
					}, WAIT_MS);
				};
			}(notice));
		}
	}

	if (typeof module !== "undefined" && module.exports) {
		module.exports = { shouldShowNotice: shouldShowNotice, watchClick: watchClick, start: start, WAIT_MS: WAIT_MS };
	} else if (typeof document !== "undefined") {
		start(window, document);
	}
})();
