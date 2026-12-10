// The order of the home page's editor screenshot buttons (website/src/editor-os.js). Run: node --test website/tests/editor_os.test.js
"use strict";
const test = require("node:test");
const assert = require("node:assert/strict");
const path = require("node:path");
const { visitorSystem, screenshotOrder, arrange } = require(path.join(__dirname, "..", "src", "editor-os.js"));

const agents = {
	windows: ["Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/131.0.0.0 Safari/537.36", "Win32", 0],
	macos: ["Mozilla/5.0 (Macintosh; Intel Mac OS X 10_15_7) AppleWebKit/605.1.15 (KHTML, like Gecko) Version/18.1 Safari/605.1.15", "MacIntel", 0],
	linux: ["Mozilla/5.0 (X11; Linux x86_64; rv:133.0) Gecko/20100101 Firefox/133.0", "Linux x86_64", 0],
	iphone: ["Mozilla/5.0 (iPhone; CPU iPhone OS 18_1 like Mac OS X) AppleWebKit/605.1.15 (KHTML, like Gecko) Version/18.1 Mobile/15E148 Safari/604.1", "iPhone", 5],
	// iPadOS Safari calls itself a Mac; only the touch points tell.
	ipad: ["Mozilla/5.0 (Macintosh; Intel Mac OS X 10_15_7) AppleWebKit/605.1.15 (KHTML, like Gecko) Version/18.1 Safari/605.1.15", "MacIntel", 5],
	// Android's agent says Linux too.
	android: ["Mozilla/5.0 (Linux; Android 14; Pixel 8) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/131.0.0.0 Mobile Safari/537.36", "Linux armv81", 5],
	unknown: ["SomeBot/1.0", "", 0],
};

test("the visitor's system from the user agent and platform", () => {
	assert.equal(visitorSystem(...agents.windows), "windows");
	assert.equal(visitorSystem(...agents.macos), "macos");
	assert.equal(visitorSystem(...agents.linux), "linux");
	assert.equal(visitorSystem(...agents.iphone), "ios");
	assert.equal(visitorSystem(...agents.ipad), "ios");
	assert.equal(visitorSystem(...agents.android), "android");
	assert.equal(visitorSystem(...agents.unknown), "");
	// Client hints' platform names.
	assert.equal(visitorSystem("", "Windows", 0), "windows");
	assert.equal(visitorSystem("", "macOS", 0), "macos");
	assert.equal(visitorSystem("Mozilla/5.0 (Linux; Android 14)", "Android", 5), "android");
});

test("first the visitor's system, then the more popular of the others: Windows, macOS, Linux", () => {
	assert.deepEqual(screenshotOrder("windows"), ["windows", "macos", "linux"]);
	assert.deepEqual(screenshotOrder("macos"), ["macos", "windows", "linux"]);
	assert.deepEqual(screenshotOrder("linux"), ["linux", "windows", "macos"]);
});

test("iOS gets macOS first, Android gets Windows first", () => {
	assert.deepEqual(screenshotOrder("ios"), ["macos", "windows", "linux"]);
	assert.deepEqual(screenshotOrder("android"), ["windows", "macos", "linux"]);
});

test("an unknown system keeps the page's own order", () => {
	assert.deepEqual(screenshotOrder(""), ["windows", "macos", "linux"]);
	assert.deepEqual(screenshotOrder(undefined), ["windows", "macos", "linux"]);
	assert.deepEqual(screenshotOrder("plan9"), ["windows", "macos", "linux"]);
});

// A tiny stand-in for the page: one block with three radio inputs and three buttons.
function fakePage() {
	// Radio inputs of one group: checking one unchecks the others, as in a browser.
	let checkedValue = "windows";
	const inputs = ["windows", "macos", "linux"].map((value) => ({
		value,
		get checked() { return checkedValue === value; },
		set checked(on) { if (on) checkedValue = value; },
	}));
	const tabs = {
		children: ["windows", "macos", "linux"].map((os) => ({ os })),
		querySelector(selector) { return this.children.find((label) => selector === '[data-os="' + label.os + '"]') || null; },
		appendChild(label) { this.children = this.children.filter((other) => other !== label).concat([label]); },
	};
	const block = {
		querySelector(selector) {
			if (selector === ".os-tabs") return tabs;
			return inputs.find((input) => selector === 'input[value="' + input.value + '"]') || null;
		},
	};
	return { document: { querySelectorAll: () => [block] }, inputs, tabs };
}

test("the buttons are put in that order and the first one's picture is shown", () => {
	const page = fakePage();
	arrange(page.document, screenshotOrder("linux"));
	assert.deepEqual(page.tabs.children.map((label) => label.os), ["linux", "windows", "macos"]);
	assert.deepEqual(page.inputs.filter((input) => input.checked).map((input) => input.value), ["linux"]);
});
