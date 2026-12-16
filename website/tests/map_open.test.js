// The map pages' OPEN IN YOUR GAME notice when END is not installed (website/src/map-open.js).
// Run: node --test website/tests/map_open.test.js
"use strict";
const test = require("node:test");
const assert = require("node:assert/strict");
const path = require("node:path");
const { shouldShowNotice, watchClick, start, WAIT_MS } = require(path.join(__dirname, "..", "src", "map-open.js"));

// A window and a document with just the listeners and the timer the script uses.
function fakePage() {
	const listeners = { window: {}, document: {} };
	const timers = [];
	function target(kind) {
		return {
			addEventListener(name, listener) {
				(listeners[kind][name] = listeners[kind][name] || []).push(listener);
			},
			removeEventListener(name, listener) {
				listeners[kind][name] = (listeners[kind][name] || []).filter((each) => each !== listener);
			},
		};
	}
	const window = Object.assign(target("window"), { setTimeout: (callback, ms) => timers.push({ callback, ms }) });
	const document = Object.assign(target("document"), { visibilityState: "visible" });
	return {
		window,
		document,
		timers,
		fire(kind, name) {
			(listeners[kind][name] || []).forEach((listener) => listener());
		},
		listenerCount() {
			return Object.values(listeners).reduce((sum, names) =>
				sum + Object.values(names).reduce((count, list) => count + list.length, 0), 0);
		},
	};
}

test("the notice shows only when nothing took the page away", () => {
	assert.equal(shouldShowNotice(false, "visible"), true);
	assert.equal(shouldShowNotice(true, "visible"), false);
	assert.equal(shouldShowNotice(false, "hidden"), false);
	assert.equal(shouldShowNotice(true, "hidden"), false);
});

test("the wait is about two seconds", () => {
	assert.equal(WAIT_MS, 2000);
});

test("a click with no program for the link shows the notice after the wait", () => {
	const page = fakePage();
	let shown = 0;
	watchClick(page.window, page.document, () => shown++, WAIT_MS);
	assert.equal(page.timers.length, 1);
	assert.equal(page.timers[0].ms, WAIT_MS);
	assert.equal(shown, 0);
	page.timers[0].callback();
	assert.equal(shown, 1);
	assert.equal(page.listenerCount(), 0);
});

test("END or the browser's question taking the focus keeps the notice hidden", () => {
	for (const [kind, name] of [["window", "blur"], ["window", "pagehide"]]) {
		const page = fakePage();
		let shown = 0;
		watchClick(page.window, page.document, () => shown++, WAIT_MS);
		page.fire(kind, name);
		page.timers[0].callback();
		assert.equal(shown, 0, name);
	}
});

test("the page hidden meanwhile keeps the notice hidden, also when it is shown again before the wait ends", () => {
	const page = fakePage();
	let shown = 0;
	watchClick(page.window, page.document, () => shown++, WAIT_MS);
	page.document.visibilityState = "hidden";
	page.fire("document", "visibilitychange");
	page.document.visibilityState = "visible";
	page.fire("document", "visibilitychange");
	page.timers[0].callback();
	assert.equal(shown, 0);
});

test("start() wires every button that has a notice next to it", () => {
	const page = fakePage();
	const notice = { hidden: true };
	const clicks = [];
	const button = {
		parentNode: { querySelector: (selector) => (selector === "[data-open-fallback]" ? notice : null) },
		addEventListener: (name, listener) => clicks.push({ name, listener }),
	};
	const lonely = { parentNode: { querySelector: () => null }, addEventListener: () => assert.fail("no notice") };
	page.document.querySelectorAll = (selector) => (selector === "a.open-game" ? [button, lonely] : []);
	start(page.window, page.document);
	assert.equal(clicks.length, 1);
	assert.equal(clicks[0].name, "click");
	clicks[0].listener();
	page.timers[0].callback();
	assert.equal(notice.hidden, false);
});
