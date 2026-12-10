/* endrts.com: the Light / Dark switch of the editor's screenshots.
 *
 * Every screenshot of the editor has a light and a dark picture: <picture> with <source data-shot-dark
 * media="(prefers-color-scheme: dark)"> and the light one in <img>. Without this script the browser picks the
 * system's theme and the switch stays hidden. With it, a block with data-theme-shots shows its switch
 * ([data-theme-switch], buttons with data-theme="light" / "dark"); the page starts in the visitor's choice from an
 * earlier visit, else in the system's theme, and a click switches every screenshot of the page at once. The choice
 * is kept in localStorage when the browser allows it. The zoom (gallery.js) opens the shown theme's picture: each
 * screenshot's link points to it and is marked data-themed.
 *
 * No inline scripts, styles or handlers (the site's Content-Security-Policy). Tests: website/tests/shot_theme.test.js
 * (node --test website/tests/shot_theme.test.js).
 */
(function () {
	"use strict";

	var STORAGE_KEY = "endShotTheme";
	var THEMES = ["light", "dark"];

	// The theme to show: the visitor's choice when there is one, else the system's.
	function themeOf(choice, systemDark) {
		return THEMES.indexOf(choice) >= 0 ? choice : systemDark ? "dark" : "light";
	}

	// The choice kept from an earlier visit, or "" (none, or storage not allowed).
	function readChoice(storage) {
		try {
			var value = storage ? storage.getItem(STORAGE_KEY) : "";
			return THEMES.indexOf(value) >= 0 ? value : "";
		} catch (error) {
			return "";
		}
	}

	// Keeps the choice; true when it was kept.
	function saveChoice(storage, theme) {
		try {
			if (!storage || THEMES.indexOf(theme) < 0) {
				return false;
			}
			storage.setItem(STORAGE_KEY, theme);
			return true;
		} catch (error) {
			return false;
		}
	}

	function closestLink(element) {
		for (var node = element; node; node = node.parentNode) {
			if (node.tagName && node.tagName.toLowerCase() === "a") {
				return node;
			}
		}
		return null;
	}

	// Shows `theme` in every themed block of the page: the pictures, their zoom links and the switches' buttons.
	function apply(document, theme) {
		var dark = theme === "dark";
		var blocks = document.querySelectorAll("[data-theme-shots]");
		for (var b = 0; b < blocks.length; b++) {
			var sources = blocks[b].querySelectorAll("source[data-shot-dark]");
			for (var s = 0; s < sources.length; s++) {
				var source = sources[s];
				// "all" always matches and "not all" never: the dark picture or the <img>'s light one.
				source.setAttribute("media", dark ? "all" : "not all");
				var picture = source.parentNode;
				var image = picture && picture.querySelector("img");
				var link = closestLink(picture);
				if (link && image) {
					link.setAttribute("href", dark ? source.getAttribute("srcset") : image.getAttribute("src"));
					link.setAttribute("data-themed", "");
				}
			}
			var switches = blocks[b].querySelectorAll("[data-theme-switch]");
			for (var w = 0; w < switches.length; w++) {
				switches[w].hidden = false;
				var buttons = switches[w].querySelectorAll("[data-theme]");
				for (var i = 0; i < buttons.length; i++) {
					buttons[i].setAttribute("aria-pressed", buttons[i].getAttribute("data-theme") === theme ? "true" : "false");
				}
			}
		}
	}

	// Wires the page: the first theme, the buttons, and the system's theme changing while no choice was made.
	function start(document, window) {
		var storage = null;
		try {
			storage = window.localStorage;
		} catch (error) {
			storage = null;
		}
		var system = window.matchMedia ? window.matchMedia("(prefers-color-scheme: dark)") : null;
		var choice = readChoice(storage);
		apply(document, themeOf(choice, system && system.matches));
		var buttons = document.querySelectorAll("[data-theme-switch] [data-theme]");
		for (var i = 0; i < buttons.length; i++) {
			buttons[i].addEventListener("click", function (event) {
				choice = event.currentTarget.getAttribute("data-theme");
				saveChoice(storage, choice);
				apply(document, choice);
			});
		}
		if (system && system.addEventListener) {
			system.addEventListener("change", function () {
				if (!choice) {
					apply(document, themeOf("", system.matches));
				}
			});
		}
	}

	if (typeof module !== "undefined" && module.exports) {
		module.exports = { STORAGE_KEY: STORAGE_KEY, themeOf: themeOf, readChoice: readChoice, saveChoice: saveChoice,
			apply: apply, start: start };
	}
	if (typeof document !== "undefined" && typeof window !== "undefined") {
		start(document, window);
	}
})();
