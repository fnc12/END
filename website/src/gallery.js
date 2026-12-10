/* endrts.com: the screenshots' zoom (lightbox) and the slideshows.
 *
 * Without this script every screenshot is a link to its picture and a slideshow is a strip that scrolls sideways,
 * its "Lines" / "Text" buttons links to the slides. With it:
 *
 * - A click on a screenshot (a link with data-zoom) zooms the picture in the page, from where it stands to the whole
 *   window, in 180 ms (no motion with prefers-reduced-motion). Esc, a click or tap anywhere, the x button or the
 *   browser's Back closes it: opening pushes a history entry, and every way of closing goes back through it. Links
 *   with the same data-zoom-group are a row: the arrow buttons, the keyboard arrows and a swipe go through them.
 * - A slideshow (data-slides) gets arrow buttons and the keyboard arrows; a swipe scrolls it natively. A zoomed slide
 *   turns the slideshow under it too, so closing returns to the slide last seen.
 *
 * No inline scripts, styles or handlers (the site's Content-Security-Policy allows only same-origin script files);
 * positions are set through element.style, which CSP allows. Tests: website/tests/gallery.test.js
 * (node --test website/tests/gallery.test.js).
 */
(function () {
	"use strict";

	var ZOOM_MS = 180;
	var SWIPE_DISTANCE = 40;
	var TAP_DISTANCE = 10;
	var HISTORY_KEY = "endLightbox";

	// ---- Pure logic (tested in node) ----

	// The index after a step, kept inside 0..count-1 (no wrap: the arrow at an end is off).
	function stepIndex(index, step, count) {
		if (count <= 0) {
			return 0;
		}
		return Math.max(0, Math.min(count - 1, index + step));
	}

	// What a key does: "next", "previous", "close" or "".
	function keyAction(key) {
		if (key === "ArrowRight" || key === "Right") {
			return "next";
		}
		if (key === "ArrowLeft" || key === "Left") {
			return "previous";
		}
		if (key === "Escape" || key === "Esc") {
			return "close";
		}
		return "";
	}

	// A finished pointer gesture of dx, dy pixels: "next" (a swipe to the left), "previous", "tap" or "" (a drag
	// that is neither: mostly up or down, or too short for a swipe and too long for a tap).
	function gesture(dx, dy) {
		var across = Math.abs(dx);
		var along = Math.abs(dy);
		if (across >= SWIPE_DISTANCE && across > along * 1.5) {
			return dx < 0 ? "next" : "previous";
		}
		if (across < TAP_DISTANCE && along < TAP_DISTANCE) {
			return "tap";
		}
		return "";
	}

	// Where a picture of natural size (width, height) stands zoomed in a viewport: as large as fits inside the margin,
	// never larger than itself, centred. {left, top, width, height} in CSS pixels.
	function fitRect(width, height, viewportWidth, viewportHeight, margin) {
		var roomWidth = Math.max(1, viewportWidth - 2 * margin);
		var roomHeight = Math.max(1, viewportHeight - 2 * margin);
		var scale = Math.min(1, roomWidth / width, roomHeight / height);
		var fitWidth = width * scale;
		var fitHeight = height * scale;
		return {
			left: (viewportWidth - fitWidth) / 2,
			top: (viewportHeight - fitHeight) / 2,
			width: fitWidth,
			height: fitHeight,
		};
	}

	// The CSS transform that draws a box laid out at `to` over `from` (transform-origin 0 0): the zoom's first frame
	// when opening and its last when closing.
	function flipTransform(from, to) {
		var round = function (value) { return Math.round(value * 1000) / 1000; };
		return "translate(" + round(from.left - to.left) + "px, " + round(from.top - to.top) + "px) scale(" +
			round(from.width / to.width) + ", " + round(from.height / to.height) + ")";
	}

	// The slide a strip scrolled to scrollLeft shows (slides as wide as the strip).
	function slideAt(scrollLeft, width, count) {
		if (width <= 0) {
			return 0;
		}
		return stepIndex(Math.round(scrollLeft / width), 0, count);
	}

	// The zoom's history entry: opening pushes one, so Back closes the zoom instead of leaving the page. Closing
	// any other way goes back through that entry, and the zoom closes when the browser says it went back (popstate).
	function ZoomHistory(history) {
		this.history = history;
		this.pushed = false;
		this.goingBack = false;
	}
	ZoomHistory.prototype.opened = function () {
		this.goingBack = false;
		try {
			this.history.pushState(Object.assign({}, this.history.state, { endLightbox: true }), "");
			this.pushed = true;
		} catch (error) {
			this.pushed = false;
		}
	};
	// The visitor closes the zoom (Esc, a click, the x). True: close now. False: Back is on its way; close on popped().
	ZoomHistory.prototype.closeAsked = function () {
		if (!this.pushed) {
			return true;
		}
		if (!this.goingBack) {
			this.goingBack = true;
			this.history.back();
		}
		return false;
	};
	// The browser went back (popstate). True: the zoom closes now.
	ZoomHistory.prototype.popped = function (zoomOpen) {
		var ours = this.pushed;
		this.pushed = false;
		this.goingBack = false;
		return Boolean(zoomOpen && ours);
	};
	// Back did not come (some browsers ignore back() in odd states): the entry is forgotten and the zoom closes.
	ZoomHistory.prototype.gaveUp = function () {
		this.pushed = false;
		this.goingBack = false;
	};

	// The file the zoom opens for a link: the one the page shows. A themed screenshot's link already points to the
	// shown theme's picture (shot-theme.js marks it data-themed): its <img> may not have loaded yet (lazy, a hidden
	// slide or system) or may still show the other theme for a moment after a switch.
	function zoomSource(link, image) {
		if (link.hasAttribute("data-themed")) {
			return link.href;
		}
		return (image && image.currentSrc) || link.href;
	}

	var api = {
		zoomSource: zoomSource,
		stepIndex: stepIndex,
		keyAction: keyAction,
		gesture: gesture,
		fitRect: fitRect,
		flipTransform: flipTransform,
		slideAt: slideAt,
		ZoomHistory: ZoomHistory,
		HISTORY_KEY: HISTORY_KEY,
	};
	if (typeof module !== "undefined" && module.exports) {
		module.exports = api;
	}
	if (typeof document === "undefined" || typeof window === "undefined") {
		return;
	}

	// ---- The page ----

	var root = document.documentElement;
	root.classList.add("js");
	var reducedMotion = window.matchMedia ? window.matchMedia("(prefers-reduced-motion: reduce)") : { matches: false };
	var russian = /^ru\b/i.test(root.lang || "");
	var words = russian
		? { close: "Закрыть", previous: "Предыдущая картинка", next: "Следующая картинка", zoom: "Картинка крупно" }
		: { close: "Close", previous: "Previous picture", next: "Next picture", zoom: "Picture, zoomed" };

	function arrowIcon(left) {
		var svg = document.createElementNS("http://www.w3.org/2000/svg", "svg");
		svg.setAttribute("viewBox", "0 0 24 24");
		svg.setAttribute("aria-hidden", "true");
		svg.setAttribute("focusable", "false");
		var path = document.createElementNS("http://www.w3.org/2000/svg", "path");
		// The chevron's box is centred in the 24 x 24 view (x 8.5 to 15.5).
		path.setAttribute("d", left ? "M15.5 5l-7 7 7 7" : "M8.5 5l7 7-7 7");
		svg.appendChild(path);
		return svg;
	}

	// -- Slideshows --

	function Slideshow(element) {
		this.element = element;
		this.track = element.querySelector(".slides-track");
		this.slides = Array.prototype.slice.call(element.querySelectorAll(".slide"));
		this.tabs = Array.prototype.slice.call(element.querySelectorAll("[data-slide-to]"));
		this.previous = element.querySelector(".slides-previous");
		this.next = element.querySelector(".slides-next");
		this.index = 0;
		element.slideshow = this;
		var self = this;
		if (this.previous) {
			this.previous.addEventListener("click", function () { self.go(self.index - 1, true); });
		}
		if (this.next) {
			this.next.addEventListener("click", function () { self.go(self.index + 1, true); });
		}
		this.tabs.forEach(function (tab) {
			tab.addEventListener("click", function (event) {
				event.preventDefault();
				self.go(Number(tab.getAttribute("data-slide-to")), true);
			});
		});
		element.addEventListener("keydown", function (event) {
			var action = keyAction(event.key);
			if ((action === "next" || action === "previous") && !event.altKey && !event.ctrlKey && !event.metaKey) {
				event.preventDefault();
				self.go(self.index + (action === "next" ? 1 : -1), true);
			}
		});
		var pending = 0;
		this.track.addEventListener("scroll", function () {
			if (pending) {
				return;
			}
			pending = window.requestAnimationFrame(function () {
				pending = 0;
				self.show(slideAt(self.track.scrollLeft, self.track.clientWidth, self.slides.length));
			});
		}, { passive: true });
		this.show(slideAt(this.track.scrollLeft, this.track.clientWidth, this.slides.length));
	}
	Slideshow.prototype.go = function (index, animated) {
		var target = stepIndex(index, 0, this.slides.length);
		var behavior = animated && !reducedMotion.matches ? "smooth" : "auto";
		if (this.track.scrollTo) {
			this.track.scrollTo({ left: target * this.track.clientWidth, behavior: behavior });
		} else {
			this.track.scrollLeft = target * this.track.clientWidth;
		}
		this.show(target);
	};
	// Marks slide `index` as the one shown: its button, the arrows at the ends, the hidden slides for screen readers.
	Slideshow.prototype.show = function (index) {
		this.index = index;
		var count = this.slides.length;
		this.tabs.forEach(function (tab) {
			var on = Number(tab.getAttribute("data-slide-to")) === index;
			if (on) {
				tab.setAttribute("aria-current", "true");
			} else {
				tab.removeAttribute("aria-current");
			}
		});
		this.slides.forEach(function (slide, number) {
			slide.setAttribute("aria-hidden", number === index ? "false" : "true");
		});
		if (this.previous) {
			this.previous.disabled = index <= 0;
		}
		if (this.next) {
			this.next.disabled = index >= count - 1;
		}
	};

	Array.prototype.forEach.call(document.querySelectorAll("[data-slides]"), function (element) {
		if (element.querySelector(".slides-track")) {
			new Slideshow(element);
		}
	});

	// -- The zoom --

	var zoomHistory = new ZoomHistory(window.history);
	var overlay = null;
	var picture = null;
	var closeButton = null;
	var previousButton = null;
	var nextButton = null;
	var row = [];
	var at = 0;
	var opener = null;
	var isOpen = false;
	var backTimer = 0;
	var doneTimer = 0;
	var pointer = null;

	function build() {
		overlay = document.createElement("div");
		overlay.className = "lightbox";
		overlay.hidden = true;
		overlay.setAttribute("role", "dialog");
		overlay.setAttribute("aria-modal", "true");
		overlay.setAttribute("aria-label", words.zoom);
		picture = document.createElement("img");
		picture.className = "lightbox-picture";
		picture.alt = "";
		picture.draggable = false;
		closeButton = document.createElement("button");
		closeButton.type = "button";
		closeButton.className = "lightbox-close";
		closeButton.setAttribute("aria-label", words.close);
		// A drawn x, centred exactly (a font's multiplication sign sits wherever the font puts it).
		var cross = document.createElementNS("http://www.w3.org/2000/svg", "svg");
		cross.setAttribute("viewBox", "0 0 24 24");
		cross.setAttribute("aria-hidden", "true");
		cross.setAttribute("focusable", "false");
		var crossPath = document.createElementNS("http://www.w3.org/2000/svg", "path");
		crossPath.setAttribute("d", "M6.5 6.5l11 11M17.5 6.5l-11 11");
		cross.appendChild(crossPath);
		closeButton.appendChild(cross);
		previousButton = document.createElement("button");
		previousButton.type = "button";
		previousButton.className = "lightbox-arrow lightbox-previous";
		previousButton.setAttribute("aria-label", words.previous);
		previousButton.appendChild(arrowIcon(true));
		nextButton = document.createElement("button");
		nextButton.type = "button";
		nextButton.className = "lightbox-arrow lightbox-next";
		nextButton.setAttribute("aria-label", words.next);
		nextButton.appendChild(arrowIcon(false));
		overlay.appendChild(picture);
		overlay.appendChild(previousButton);
		overlay.appendChild(nextButton);
		overlay.appendChild(closeButton);
		document.body.appendChild(overlay);

		closeButton.addEventListener("click", function () { askClose(); });
		previousButton.addEventListener("click", function () { move(-1); });
		nextButton.addEventListener("click", function () { move(1); });
		overlay.addEventListener("pointerdown", function (event) {
			if (event.isPrimary === false || (event.target.closest && event.target.closest("button"))) {
				pointer = null;
				return;
			}
			pointer = { x: event.clientX, y: event.clientY };
		});
		overlay.addEventListener("pointerup", function (event) {
			if (!pointer) {
				return;
			}
			var kind = gesture(event.clientX - pointer.x, event.clientY - pointer.y);
			pointer = null;
			if (kind === "tap") {
				askClose();
			} else if (kind === "next" || kind === "previous") {
				move(kind === "next" ? 1 : -1);
			}
		});
		overlay.addEventListener("pointercancel", function () { pointer = null; });
	}

	function thumbnailOf(link) {
		return link.querySelector("img");
	}

	// The thumbnail's box on screen, or null when it is not to be seen (hidden or scrolled out of the window).
	function boxOf(link) {
		var image = thumbnailOf(link);
		if (!image) {
			return null;
		}
		var box = image.getBoundingClientRect();
		if (box.width < 2 || box.height < 2 || box.bottom < 0 || box.top > window.innerHeight ||
			box.right < 0 || box.left > window.innerWidth) {
			return null;
		}
		return { left: box.left, top: box.top, width: box.width, height: box.height };
	}

	function naturalSize(link) {
		var image = thumbnailOf(link);
		var width = image && (image.naturalWidth || Number(image.getAttribute("width")));
		var height = image && (image.naturalHeight || Number(image.getAttribute("height")));
		return width && height ? { width: width, height: height } : { width: 1600, height: 1000 };
	}

	function margin() {
		return window.innerWidth <= 600 ? 12 : 48;
	}

	// Lays the zoomed picture out for row[at]: its file (the one the page shows: light or dark), alt and place.
	function place() {
		var link = row[at];
		var image = thumbnailOf(link);
		var size = naturalSize(link);
		var target = fitRect(size.width, size.height, window.innerWidth, window.innerHeight, margin());
		picture.src = zoomSource(link, image);
		picture.alt = image ? image.alt : "";
		picture.style.left = target.left + "px";
		picture.style.top = target.top + "px";
		picture.style.width = target.width + "px";
		picture.style.height = target.height + "px";
		var many = row.length > 1;
		previousButton.hidden = !many;
		nextButton.hidden = !many;
		previousButton.disabled = at <= 0;
		nextButton.disabled = at >= row.length - 1;
		return target;
	}

	function rowOf(link) {
		var group = link.getAttribute("data-zoom-group");
		if (!group) {
			return [link];
		}
		return Array.prototype.filter.call(document.querySelectorAll("a[data-zoom]"), function (other) {
			return other.getAttribute("data-zoom-group") === group;
		});
	}

	// The slideshow a link is a slide of turns along with the zoom.
	function followSlideshow(link) {
		var show = link.closest && link.closest("[data-slides]");
		if (show && show.slideshow) {
			var slides = show.slideshow.slides;
			for (var number = 0; number < slides.length; number++) {
				if (slides[number].contains(link)) {
					show.slideshow.go(number, false);
				}
			}
		}
	}

	function open(link) {
		if (!overlay) {
			build();
		}
		window.clearTimeout(doneTimer);
		row = rowOf(link);
		at = Math.max(0, row.indexOf(link));
		opener = link;
		isOpen = true;
		var from = boxOf(link);
		overlay.hidden = false;
		overlay.classList.remove("closing", "unseen");
		root.classList.add("lightbox-on");
		var target = place();
		var animate = from && !reducedMotion.matches;
		picture.style.transition = "none";
		picture.style.transform = animate ? flipTransform(from, target) : "none";
		// The first frame drawn where the thumbnail is, then the transition to the whole window.
		void picture.offsetWidth;
		picture.style.transition = "";
		picture.style.transform = "none";
		overlay.classList.add("open");
		zoomHistory.opened();
		closeButton.focus({ preventScroll: true });
	}

	function move(step) {
		var next = stepIndex(at, step, row.length);
		if (next === at) {
			return;
		}
		at = next;
		picture.style.transition = "none";
		picture.style.transform = "none";
		place();
		followSlideshow(row[at]);
	}

	function askClose() {
		if (!isOpen) {
			return;
		}
		if (zoomHistory.closeAsked()) {
			close();
			return;
		}
		window.clearTimeout(backTimer);
		backTimer = window.setTimeout(function () {
			zoomHistory.gaveUp();
			close();
		}, 400);
	}

	// The zoom shrinks back onto the thumbnail (or fades when that is out of sight) and goes.
	function close() {
		window.clearTimeout(backTimer);
		if (!isOpen) {
			return;
		}
		isOpen = false;
		var link = row[at] || opener;
		var to = boxOf(link);
		var target = {
			left: parseFloat(picture.style.left),
			top: parseFloat(picture.style.top),
			width: parseFloat(picture.style.width),
			height: parseFloat(picture.style.height),
		};
		overlay.classList.remove("open");
		overlay.classList.add("closing");
		overlay.classList.toggle("unseen", !to);
		picture.style.transition = "";
		if (to && !reducedMotion.matches) {
			picture.style.transform = flipTransform(to, target);
		}
		var done = function () {
			overlay.hidden = true;
			overlay.classList.remove("closing", "unseen");
			picture.style.transform = "none";
			picture.removeAttribute("src");
			root.classList.remove("lightbox-on");
		};
		if (reducedMotion.matches) {
			done();
		} else {
			doneTimer = window.setTimeout(done, ZOOM_MS + 20);
		}
		var focusTarget = link && link.closest && link.closest("[data-slides]") ? link.closest("[data-slides]").querySelector(".slides-track") : link;
		if (focusTarget && focusTarget.focus) {
			focusTarget.focus({ preventScroll: true });
		}
	}

	document.addEventListener("click", function (event) {
		if (event.defaultPrevented || event.button !== 0 || event.metaKey || event.ctrlKey || event.shiftKey || event.altKey) {
			return;
		}
		var link = event.target.closest && event.target.closest("a[data-zoom]");
		if (!link || !thumbnailOf(link)) {
			return;
		}
		event.preventDefault();
		open(link);
	});

	document.addEventListener("keydown", function (event) {
		if (!isOpen) {
			return;
		}
		var action = keyAction(event.key);
		if (action === "close") {
			event.preventDefault();
			askClose();
		} else if (action === "next" || action === "previous") {
			event.preventDefault();
			move(action === "next" ? 1 : -1);
		} else if (event.key === "Tab") {
			// Focus stays on the zoom's buttons.
			var buttons = [previousButton, nextButton, closeButton].filter(function (button) {
				return !button.hidden && !button.disabled;
			});
			var index = buttons.indexOf(document.activeElement);
			event.preventDefault();
			var next = buttons[(index + (event.shiftKey ? buttons.length - 1 : 1) + buttons.length) % buttons.length];
			if (next) {
				next.focus();
			}
		}
	});

	window.addEventListener("popstate", function () {
		if (zoomHistory.popped(isOpen)) {
			close();
		}
	});

	window.addEventListener("resize", function () {
		if (isOpen) {
			picture.style.transition = "none";
			place();
		}
	});
})();
