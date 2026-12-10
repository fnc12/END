// The screenshots' zoom and the slideshows (website/src/gallery.js). Run: node --test website/tests/gallery.test.js
"use strict";
const test = require("node:test");
const assert = require("node:assert/strict");
const path = require("node:path");
const { stepIndex, keyAction, gesture, fitRect, flipTransform, slideAt, ZoomHistory } =
	require(path.join(__dirname, "..", "src", "gallery.js"));

test("a step stays inside the slides: no wrap at the ends", () => {
	assert.equal(stepIndex(0, 1, 2), 1);
	assert.equal(stepIndex(1, 1, 2), 1);
	assert.equal(stepIndex(0, -1, 2), 0);
	assert.equal(stepIndex(1, -1, 2), 0);
	assert.equal(stepIndex(5, 0, 2), 1);
	assert.equal(stepIndex(0, 1, 1), 0);
	assert.equal(stepIndex(0, 1, 0), 0);
});

test("keys: the arrows turn, Esc closes, others do nothing", () => {
	assert.equal(keyAction("ArrowRight"), "next");
	assert.equal(keyAction("ArrowLeft"), "previous");
	assert.equal(keyAction("Escape"), "close");
	// Old Edge and IE names.
	assert.equal(keyAction("Right"), "next");
	assert.equal(keyAction("Left"), "previous");
	assert.equal(keyAction("Esc"), "close");
	assert.equal(keyAction("ArrowUp"), "");
	assert.equal(keyAction("Enter"), "");
	assert.equal(keyAction(" "), "");
});

test("a swipe to the left is next, to the right previous; a short touch is a tap", () => {
	assert.equal(gesture(-120, 10), "next");
	assert.equal(gesture(120, -10), "previous");
	assert.equal(gesture(-40, 0), "next");
	assert.equal(gesture(3, -4), "tap");
	assert.equal(gesture(0, 0), "tap");
	// Mostly up or down: neither a swipe nor a tap (nothing happens).
	assert.equal(gesture(-60, 80), "");
	assert.equal(gesture(0, 200), "");
	// Too long for a tap, too short for a swipe.
	assert.equal(gesture(25, 0), "");
});

test("the zoomed picture fits the window inside the margin, centred, never larger than itself", () => {
	// A 1600x1064 screenshot in a 1440x800 window with 48 px margins: the height limits it.
	const wide = fitRect(1600, 1064, 1440, 800, 48);
	assert.ok(Math.abs(wide.height - 704) < 1e-9);
	assert.ok(Math.abs(wide.width - 704 * 1600 / 1064) < 1e-9);
	assert.ok(Math.abs(wide.left - (1440 - wide.width) / 2) < 1e-9);
	assert.ok(Math.abs(wide.top - 48) < 1e-9);
	// In a 1280x900 window the width does.
	const desk = fitRect(1600, 1064, 1280, 900, 48);
	assert.equal(desk.width, 1184);
	assert.equal(desk.left, 48);
	// On a 390 px phone the width limits it.
	const phone = fitRect(1600, 1064, 390, 844, 12);
	assert.equal(phone.width, 366);
	assert.equal(phone.left, 12);
	assert.ok(Math.abs(phone.top - (844 - phone.height) / 2) < 1e-9);
	// A small picture in a big window keeps its own size.
	assert.deepEqual(fitRect(400, 300, 1920, 1080, 48), { left: 760, top: 390, width: 400, height: 300 });
	// A window smaller than the margins still gives a picture.
	const tiny = fitRect(1600, 1064, 50, 50, 48);
	assert.ok(tiny.width > 0 && tiny.height > 0);
});

test("the zoom's first frame draws the full picture over its thumbnail", () => {
	const target = { left: 100, top: 50, width: 1000, height: 600 };
	const thumb = { left: 300, top: 650, width: 500, height: 300 };
	assert.equal(flipTransform(thumb, target), "translate(200px, 600px) scale(0.5, 0.5)");
	assert.equal(flipTransform(target, target), "translate(0px, 0px) scale(1, 1)");
	// Rounded to a thousandth of a pixel.
	assert.equal(flipTransform({ left: 0, top: 0, width: 1, height: 1 }, { left: 0, top: 0, width: 3, height: 3 }),
		"translate(0px, 0px) scale(0.333, 0.333)");
});

test("the slide a strip shows from where it is scrolled", () => {
	assert.equal(slideAt(0, 358, 2), 0);
	assert.equal(slideAt(358, 358, 2), 1);
	// Half way snaps to the nearer one.
	assert.equal(slideAt(170, 358, 2), 0);
	assert.equal(slideAt(190, 358, 2), 1);
	// Overscroll and a strip not laid out yet.
	assert.equal(slideAt(900, 358, 2), 1);
	assert.equal(slideAt(-20, 358, 2), 0);
	assert.equal(slideAt(100, 0, 2), 0);
});

// window.history as the zoom uses it: pushState, back (popstate comes later, as in a browser) and state.
function fakeHistory() {
	const history = {
		entries: [{ page: true }],
		at: 0,
		backs: 0,
		get state() { return this.entries[this.at]; },
		pushState(state) {
			this.entries = this.entries.slice(0, this.at + 1).concat([state]);
			this.at += 1;
		},
		back() {
			this.backs += 1;
			if (this.at > 0) this.at -= 1;
		},
	};
	return history;
}

test("opening the zoom pushes a history entry that keeps the page's own state", () => {
	const history = fakeHistory();
	const zoom = new ZoomHistory(history);
	zoom.opened();
	assert.equal(history.entries.length, 2);
	assert.deepEqual(history.state, { page: true, endLightbox: true });
});

test("Back closes the zoom", () => {
	const history = fakeHistory();
	const zoom = new ZoomHistory(history);
	zoom.opened();
	history.back();
	assert.equal(zoom.popped(true), true);
	// A later Back belongs to the page, not to the closed zoom.
	assert.equal(zoom.popped(false), false);
});

test("Esc, a click or the x close through Back, once, and the zoom closes when Back arrives", () => {
	const history = fakeHistory();
	const zoom = new ZoomHistory(history);
	zoom.opened();
	assert.equal(zoom.closeAsked(), false);
	assert.equal(history.backs, 1);
	// A second click before popstate does not go back twice (that would leave the page).
	assert.equal(zoom.closeAsked(), false);
	assert.equal(history.backs, 1);
	assert.equal(zoom.popped(true), true);
	assert.equal(history.at, 0);
});

test("without a history entry (pushState refused) the zoom closes at once", () => {
	const history = fakeHistory();
	history.pushState = () => { throw new Error("SecurityError"); };
	const zoom = new ZoomHistory(history);
	zoom.opened();
	assert.equal(zoom.closeAsked(), true);
	assert.equal(history.backs, 0);
});

test("when Back never comes, the zoom gives up waiting and the next opening starts clean", () => {
	const history = fakeHistory();
	history.back = function () { this.backs += 1; };
	const zoom = new ZoomHistory(history);
	zoom.opened();
	assert.equal(zoom.closeAsked(), false);
	zoom.gaveUp();
	assert.equal(zoom.popped(false), false);
	zoom.opened();
	assert.equal(zoom.closeAsked(), false);
	assert.equal(history.backs, 2);
});

test("a popstate of another page entry while the zoom is closed changes nothing", () => {
	const history = fakeHistory();
	const zoom = new ZoomHistory(history);
	assert.equal(zoom.popped(false), false);
	assert.equal(zoom.closeAsked(), true);
});
