/* endrts.com: the home page's editor screenshots open on the visitor's system.
 *
 * The page works without this script: its buttons are Windows, macOS, Linux and Windows is shown. With it, the first
 * button (and the picture shown) is the visitor's system, then the more popular of the other two (Windows, then macOS,
 * then Linux). An iPhone or iPad visitor gets macOS first, an Android one Windows. Tests: website/tests/editor_os.test.js
 * (node --test website/tests/editor_os.test.js).
 */
(function () {
	"use strict";

	// By popularity, the order when the visitor's system is not known.
	var SYSTEMS = ["windows", "macos", "linux"];

	// The visitor's system from what the browser tells: "windows", "macos", "linux", "ios", "android" or "" (unknown).
	// maxTouchPoints tells an iPad that calls itself a Mac (iPadOS Safari) from a real Mac.
	function visitorSystem(userAgent, platform, maxTouchPoints) {
		var agent = String(userAgent || "");
		var place = String(platform || "");
		if (/Android/i.test(agent)) {
			return "android";
		}
		if (/iPhone|iPad|iPod/i.test(agent) || /^(iPhone|iPad|iPod)/i.test(place)) {
			return "ios";
		}
		if (/Mac/i.test(place) || /Macintosh|Mac OS X/i.test(agent)) {
			return (maxTouchPoints || 0) > 1 ? "ios" : "macos";
		}
		if (/^Win/i.test(place) || /Windows/i.test(agent)) {
			return "windows";
		}
		if (/Linux|X11|BSD/i.test(place) || /Linux|X11|BSD/i.test(agent)) {
			return "linux";
		}
		return "";
	}

	// The three systems in button order for a visitor on `system` (what visitorSystem says).
	function screenshotOrder(system) {
		var first = system === "ios" ? "macos" : system === "android" ? "windows" : system;
		if (SYSTEMS.indexOf(first) < 0) {
			first = SYSTEMS[0];
		}
		return [first].concat(SYSTEMS.filter(function (other) { return other !== first; }));
	}

	// Puts the buttons of every screenshot block on the page in that order and shows the first one's picture.
	function arrange(document, order) {
		var blocks = document.querySelectorAll("[data-os-shots]");
		for (var b = 0; b < blocks.length; b++) {
			var tabs = blocks[b].querySelector(".os-tabs");
			for (var i = 0; i < order.length; i++) {
				var label = tabs && tabs.querySelector('[data-os="' + order[i] + '"]');
				if (label) {
					tabs.appendChild(label);
				}
			}
			var input = blocks[b].querySelector('input[value="' + order[0] + '"]');
			if (input) {
				input.checked = true;
			}
		}
	}

	if (typeof module !== "undefined" && module.exports) {
		module.exports = { visitorSystem: visitorSystem, screenshotOrder: screenshotOrder, arrange: arrange };
	}
	if (typeof document !== "undefined" && typeof navigator !== "undefined") {
		var platform = (navigator.userAgentData && navigator.userAgentData.platform) || navigator.platform;
		arrange(document, screenshotOrder(visitorSystem(navigator.userAgent, platform, navigator.maxTouchPoints)));
	}
})();
