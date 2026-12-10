// The editor screenshots' Light / Dark switch (website/src/shot-theme.js). Run: node --test website/tests/shot_theme.test.js
"use strict";
const test = require("node:test");
const assert = require("node:assert/strict");
const path = require("node:path");
const { STORAGE_KEY, themeOf, readChoice, saveChoice, apply, start } =
	require(path.join(__dirname, "..", "src", "shot-theme.js"));
const { zoomSource } = require(path.join(__dirname, "..", "src", "gallery.js"));

test("the theme: the visitor's choice, else the system's", () => {
	assert.equal(themeOf("", false), "light");
	assert.equal(themeOf("", true), "dark");
	assert.equal(themeOf("light", true), "light");
	assert.equal(themeOf("dark", false), "dark");
	// Junk in the storage is no choice.
	assert.equal(themeOf("purple", true), "dark");
	assert.equal(themeOf(null, false), "light");
});

function memoryStorage() {
	const values = new Map();
	return {
		getItem: (key) => (values.has(key) ? values.get(key) : null),
		setItem: (key, value) => values.set(key, String(value)),
		values,
	};
}

// Safari's private mode of old, a blocked site storage: every call throws.
const throwingStorage = {
	getItem() { throw new Error("SecurityError"); },
	setItem() { throw new Error("QuotaExceededError"); },
};

test("the choice is kept in the storage and read back", () => {
	const storage = memoryStorage();
	assert.equal(readChoice(storage), "");
	assert.equal(saveChoice(storage, "dark"), true);
	assert.equal(storage.values.get(STORAGE_KEY), "dark");
	assert.equal(readChoice(storage), "dark");
	assert.equal(saveChoice(storage, "light"), true);
	assert.equal(readChoice(storage), "light");
	assert.equal(saveChoice(storage, "sepia"), false);
	assert.equal(readChoice(storage), "light");
	storage.values.set(STORAGE_KEY, "sepia");
	assert.equal(readChoice(storage), "");
});

test("without a storage, or one that throws, there is no choice and nothing breaks", () => {
	assert.equal(readChoice(null), "");
	assert.equal(saveChoice(null, "dark"), false);
	assert.equal(readChoice(throwingStorage), "");
	assert.equal(saveChoice(throwingStorage, "dark"), false);
});

// A tiny stand-in for the page: elements with attributes, parents and the selectors shot-theme.js uses.
class Element {
	constructor(tag, attributes = {}, children = []) {
		this.tagName = tag.toUpperCase();
		this.attributes = new Map(Object.entries(attributes));
		this.children = [];
		this.parentNode = null;
		this.hidden = this.attributes.has("hidden");
		this.listeners = {};
		children.forEach((child) => this.append(child));
	}
	append(child) { child.parentNode = this; this.children.push(child); return child; }
	getAttribute(name) { return this.attributes.has(name) ? this.attributes.get(name) : null; }
	setAttribute(name, value) { this.attributes.set(name, String(value)); }
	hasAttribute(name) { return this.attributes.has(name); }
	get href() { return this.getAttribute("href"); }
	addEventListener(type, listener) { (this.listeners[type] = this.listeners[type] || []).push(listener); }
	click() { (this.listeners.click || []).forEach((listener) => listener({ currentTarget: this })); }
	descendants() { return this.children.flatMap((child) => [child, ...child.descendants()]); }
	matches(selector) {
		// One compound selector: a tag and/or [attribute]s.
		const match = /^([a-z]*)((?:\[[a-z-]+\])*)$/.exec(selector);
		if (!match) throw new Error("unsupported selector " + selector);
		const names = (match[2].match(/[a-z-]+/g) || []);
		return (!match[1] || this.tagName === match[1].toUpperCase()) && names.every((name) => this.hasAttribute(name));
	}
	querySelectorAll(selector) {
		const parts = selector.split(" ");
		let found = [this];
		for (const part of parts) {
			found = [...new Set(found.flatMap((element) => element.descendants().filter((child) => child.matches(part))))];
		}
		return found;
	}
	querySelector(selector) { return this.querySelectorAll(selector)[0] || null; }
}

function shot(name) {
	const source = new Element("source", { srcset: "/img/editor/" + name + "-dark.webp", media: "(prefers-color-scheme: dark)", "data-shot-dark": "" });
	const image = new Element("img", { src: "/img/editor/" + name + "-light.webp" });
	const link = new Element("a", { href: "/img/editor/" + name + "-light.webp", "data-zoom": "" }, [new Element("picture", {}, [source, image])]);
	return { link, source, image };
}

function themeSwitch() {
	return new Element("div", { "data-theme-switch": "", hidden: "" }, [
		new Element("button", { "data-theme": "light", "aria-pressed": "false" }),
		new Element("button", { "data-theme": "dark", "aria-pressed": "false" }),
	]);
}

// The home page: the systems' block and the trigger slideshow, each with its switch, and a plain screenshot.
function fakePage() {
	const shots = ["windows", "macos", "linux", "triggers-lines", "triggers-code"].map(shot);
	const systems = new Element("figure", { "data-theme-shots": "" }, [...shots.slice(0, 3).map((s) => s.link), themeSwitch()]);
	const slides = new Element("figure", { "data-theme-shots": "" }, [...shots.slice(3).map((s) => s.link), themeSwitch()]);
	const plain = new Element("a", { href: "/img/hormuz-battle.jpg", "data-zoom": "" }, [new Element("img", { src: "/img/hormuz-battle.jpg" })]);
	const body = new Element("body", {}, [systems, slides, plain]);
	return { document: body, shots, plain, switches: body.querySelectorAll("[data-theme-switch]") };
}

function pressed(page) {
	return page.switches.map((element) => element.querySelectorAll("[data-theme]")
		.filter((button) => button.getAttribute("aria-pressed") === "true").map((button) => button.getAttribute("data-theme")).join());
}

test("dark: every themed picture, its zoom link and both switches show dark", () => {
	const page = fakePage();
	apply(page.document, "dark");
	for (const { link, source } of page.shots) {
		assert.equal(source.getAttribute("media"), "all");
		assert.equal(link.href, source.getAttribute("srcset"));
		assert.equal(zoomSource(link, null), source.getAttribute("srcset"));
	}
	assert.deepEqual(pressed(page), ["dark", "dark"]);
	assert.deepEqual(page.switches.map((element) => element.hidden), [false, false]);
	// A screenshot without themes is left alone.
	assert.equal(page.plain.href, "/img/hormuz-battle.jpg");
	assert.equal(page.plain.hasAttribute("data-themed"), false);
});

test("light: the <img>'s picture, even on a dark system", () => {
	const page = fakePage();
	apply(page.document, "dark");
	apply(page.document, "light");
	for (const { link, source, image } of page.shots) {
		assert.equal(source.getAttribute("media"), "not all");
		assert.equal(link.href, image.getAttribute("src"));
		// The zoom opens the light file even when the <img> still shows the dark one (or has not loaded).
		assert.equal(zoomSource(link, { currentSrc: "https://endrts.com" + source.getAttribute("srcset") }), image.getAttribute("src"));
	}
	assert.deepEqual(pressed(page), ["light", "light"]);
});

test("the zoom of a screenshot without themes opens what the page shows", () => {
	const page = fakePage();
	assert.equal(zoomSource(page.plain, { currentSrc: "https://endrts.com/img/hormuz-battle.jpg" }), "https://endrts.com/img/hormuz-battle.jpg");
	assert.equal(zoomSource(page.plain, { currentSrc: "" }), "/img/hormuz-battle.jpg");
});

function fakeWindow(storage, systemDark) {
	const listeners = [];
	const system = { matches: systemDark, addEventListener: (type, listener) => listeners.push(listener) };
	return {
		get localStorage() { if (storage === "throws") throw new Error("SecurityError"); return storage; },
		matchMedia: () => system,
		turnSystem(dark) { system.matches = dark; listeners.forEach((listener) => listener()); },
	};
}

test("a first visit starts in the system's theme and follows it until the visitor picks one", () => {
	for (const dark of [false, true]) {
		const page = fakePage();
		const window = fakeWindow(memoryStorage(), dark);
		start(page.document, window);
		assert.deepEqual(pressed(page), dark ? ["dark", "dark"] : ["light", "light"]);
		window.turnSystem(!dark);
		assert.deepEqual(pressed(page), dark ? ["light", "light"] : ["dark", "dark"]);
	}
});

test("a click switches every screenshot of the page, is kept, and the next visit starts in it", () => {
	const storage = memoryStorage();
	const page = fakePage();
	const window = fakeWindow(storage, false);
	start(page.document, window);
	// The slideshow's Dark button turns the systems' block too.
	page.switches[1].children[1].click();
	assert.deepEqual(pressed(page), ["dark", "dark"]);
	assert.ok(page.shots.every(({ link, source }) => link.href === source.getAttribute("srcset")));
	assert.equal(storage.values.get(STORAGE_KEY), "dark");
	// The system turning light no longer changes the visitor's choice.
	window.turnSystem(false);
	assert.deepEqual(pressed(page), ["dark", "dark"]);
	page.switches[0].children[0].click();
	assert.deepEqual(pressed(page), ["light", "light"]);
	assert.ok(page.shots.every(({ link, image }) => link.href === image.getAttribute("src")));

	const next = fakePage();
	start(next.document, fakeWindow(storage, true));
	assert.deepEqual(pressed(next), ["light", "light"]);
});

test("without a working storage the switch still works for the page", () => {
	const page = fakePage();
	start(page.document, fakeWindow("throws", true));
	assert.deepEqual(pressed(page), ["dark", "dark"]);
	page.switches[0].children[0].click();
	assert.deepEqual(pressed(page), ["light", "light"]);
});
