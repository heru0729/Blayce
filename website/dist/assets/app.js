(() => {
  "use strict";

  const header = document.querySelector(".site-header");
  const onScroll = () => {
    if (!header) return;
    header.classList.toggle("scrolled", window.scrollY > 8);
  };
  onScroll();
  window.addEventListener("scroll", onScroll, { passive: true });

  const toggle = document.querySelector(".nav-toggle");
  const nav = document.querySelector(".nav");
  if (toggle && nav) {
    toggle.addEventListener("click", () => {
      const open = nav.classList.toggle("open");
      toggle.setAttribute("aria-expanded", String(open));
    });
    nav.addEventListener("click", (event) => {
      if (event.target.closest("a")) {
        nav.classList.remove("open");
        toggle.setAttribute("aria-expanded", "false");
      }
    });
  }

  // Manual language choice wins over browser detection.
  document.querySelectorAll(".lang-switch a").forEach((link) => {
    link.addEventListener("click", () => {
      const lang = link.getAttribute("hreflang") || "en";
      try {
        localStorage.setItem("nexus.lang", lang);
      } catch (_) {
        /* storage may be disabled */
      }
    });
  });

  // Browser-language initial choice only on the English home page.
  const isEnglishHome =
    location.pathname === "/" || location.pathname === "/index.html";
  if (isEnglishHome) {
    let stored = null;
    try {
      stored = localStorage.getItem("nexus.lang");
    } catch (_) {
      stored = null;
    }
    const browserJapanese = (navigator.language || "").toLowerCase()
      .startsWith("ja");
    if (!stored && browserJapanese) {
      location.replace("/ja/");
      return;
    }
  }

  // Copy buttons for code blocks.
  document.querySelectorAll("pre").forEach((block) => {
    const button = document.createElement("button");
    button.type = "button";
    button.className = "copy-code";
    button.textContent = "Copy";
    button.setAttribute("aria-label", "Copy code");
    button.style.cssText =
      "position:absolute;top:8px;right:8px;padding:4px 8px;border-radius:6px;" +
      "border:1px solid rgba(148,163,184,.25);background:rgba(15,23,42,.9);" +
      "color:#cbd5e1;font:600 11px ui-monospace,monospace;cursor:pointer;";
    block.style.position = "relative";
    block.appendChild(button);
    button.addEventListener("click", async () => {
      const text = block.innerText.replace(/\nCopy$/, "");
      try {
        await navigator.clipboard.writeText(text);
        button.textContent = "Copied";
      } catch (_) {
        const area = document.createElement("textarea");
        area.value = text;
        document.body.appendChild(area);
        area.select();
        document.execCommand("copy");
        area.remove();
        button.textContent = "Copied";
      }
      setTimeout(() => {
        button.textContent = "Copy";
      }, 1400);
    });
  });

  // Subtle reveal animation, disabled for reduced motion.
  if (!window.matchMedia("(prefers-reduced-motion: reduce)").matches &&
      "IntersectionObserver" in window) {
    const observer = new IntersectionObserver((entries) => {
      entries.forEach((entry) => {
        if (entry.isIntersecting) {
          entry.target.classList.add("visible");
          observer.unobserve(entry.target);
        }
      });
    }, { threshold: 0.12 });
    document.querySelectorAll(".reveal").forEach((element) => {
      observer.observe(element);
    });
  } else {
    document.querySelectorAll(".reveal").forEach((element) => {
      element.classList.add("visible");
    });
  }

  const year = document.querySelector("[data-year]");
  if (year) {
    year.textContent = String(new Date().getFullYear());
  }
})();
