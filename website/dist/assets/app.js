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
      location.replace("ja/");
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

  // Local API Explorer. Requests are sent only after an explicit click.
  const endpointSelect = document.querySelector("#api-endpoint");
  if (endpointSelect) {
    const baseInput = document.querySelector("#api-base");
    const keyInput = document.querySelector("#api-key");
    const pathInput = document.querySelector("#api-path");
    const bodyInput = document.querySelector("#api-body");
    const responseBox = document.querySelector("#api-response");
    const statusBox = document.querySelector("#api-status");
    const sendButton = document.querySelector("#api-send");
    const copyButton = document.querySelector("#api-copy");
    let specification = null;
    const operations = new Map();

    const setStatus = (text) => {
      if (statusBox) statusBox.textContent = text;
    };
    const exampleBody = (method, path, operation) => {
      const explicit = operation?.requestBody?.content?.["application/json"]
        ?.example;
      if (explicit !== undefined) return JSON.stringify(explicit, null, 2);
      if (path === "/v1/chat/completions") {
        return JSON.stringify({ messages: [{ role: "user", content: "Hello" }],
          max_tokens: 16, temperature: 0 }, null, 2);
      }
      if (path === "/v1/completions") {
        return JSON.stringify({ prompt: "Once upon a time", max_tokens: 8,
          temperature: 0 }, null, 2);
      }
      if (path === "/v1/embeddings") {
        return JSON.stringify({ input: "Hello" }, null, 2);
      }
      if (path === "/v1/models/load") {
        return JSON.stringify({ path: "D:\\models\\model.gguf" }, null, 2);
      }
      if (path === "/v1/sessions") {
        return method === "POST" ? JSON.stringify(
          { system_prompt: "Be concise." }, null, 2) : "";
      }
      if (path.endsWith("/messages")) {
        return JSON.stringify({ role: "user", content: "Hello" }, null, 2);
      }
      if (path.endsWith("/completions")) {
        return JSON.stringify({ prompt: "Hello", max_tokens: 16 }, null, 2);
      }
      return method === "GET" || method === "DELETE" ? "" : "{}";
    };
    const selectOperation = () => {
      const entry = operations.get(endpointSelect.value);
      if (!entry) return;
      pathInput.value = entry.path;
      bodyInput.value = exampleBody(entry.method, entry.path,
                                    entry.operation);
    };
    const isLoopback = (value) => {
      try {
        const url = new URL(value);
        return (url.protocol === "http:" || url.protocol === "https:") &&
          ["127.0.0.1", "localhost", "::1", "[::1]"].includes(url.hostname);
      } catch (_) {
        return false;
      }
    };

    fetch("/openapi.json", { cache: "no-store" })
      .then((response) => {
        if (!response.ok) throw new Error(`HTTP ${response.status}`);
        return response.json();
      })
      .then((spec) => {
        specification = spec;
        endpointSelect.innerHTML = "";
        Object.entries(spec.paths || {}).forEach(([path, methods]) => {
          Object.entries(methods || {}).forEach(([method, operation]) => {
            if (["get", "post", "delete"].includes(method)) {
              const value = `${method.toUpperCase()} ${path}`;
              operations.set(value, { method: method.toUpperCase(), path,
                operation });
              const option = document.createElement("option");
              option.value = value;
              option.textContent = value;
              endpointSelect.appendChild(option);
            }
          });
        });
        const server = spec.servers?.[0]?.url;
        if (server && baseInput) baseInput.value = server;
        selectOperation();
        setStatus("OpenAPI 3.1 loaded. Requests are sent only on Send.");
      })
      .catch((error) => {
        endpointSelect.innerHTML = "<option>OpenAPI load failed</option>";
        setStatus(`OpenAPI load failed: ${error.message}`);
      });

    endpointSelect.addEventListener("change", selectOperation);

    sendButton?.addEventListener("click", async () => {
      if (!specification) return;
      const base = (baseInput?.value || "").replace(/\/+$/, "");
      if (!isLoopback(base)) {
        setStatus("Only a loopback API base URL is allowed.");
        return;
      }
      const entry = operations.get(endpointSelect.value);
      if (!entry) return;
      const path = pathInput?.value?.trim() || entry.path;
      if (!path.startsWith("/")) {
        setStatus("Path must start with /.");
        return;
      }
      const headers = { Accept: "application/json" };
      const key = keyInput?.value?.trim();
      if (key) headers.Authorization = `Bearer ${key}`;
      let body;
      const method = entry.method;
      if (!["GET", "HEAD", "DELETE"].includes(method) ||
          (bodyInput?.value || "").trim()) {
        body = (bodyInput?.value || "").trim();
        if (body) headers["Content-Type"] = "application/json";
      }
      sendButton.disabled = true;
      setStatus("Sending local request…");
      const started = performance.now();
      try {
        const response = await fetch(base + path, { method, headers, body });
        const text = await response.text();
        if (responseBox) {
          responseBox.textContent =
            `${response.status} ${response.statusText}\n` +
            `Content-Type: ${response.headers.get("content-type") || ""}\n\n` +
            text;
        }
        setStatus(`Completed in ${Math.round(performance.now() - started)} ms.`);
      } catch (error) {
        if (responseBox) {
          responseBox.textContent = `Network/CORS error: ${error.message}\n\n` +
            "Start the API server with " +
            "--cors-origin http://127.0.0.1:4174 (or your preview origin).";
        }
        setStatus("Request failed; see response panel.");
      } finally {
        sendButton.disabled = false;
      }
    });

    copyButton?.addEventListener("click", async () => {
      const entry = operations.get(endpointSelect.value);
      if (!entry) return;
      const base = (baseInput?.value || "http://127.0.0.1:8080")
        .replace(/\/+$/, "");
      const path = pathInput?.value?.trim() || entry.path;
      const body = (bodyInput?.value || "").trim();
      let command = `curl -X ${entry.method} "${base}${path}" \\\n` +
        `  -H "Authorization: Bearer $NEXUS_API_KEY" \\\n` +
        `  -H "Content-Type: application/json"`;
      if (body) command += ` \\\n  -d '${body.replace(/'/g, "'\\''")}'`;
      try {
        await navigator.clipboard.writeText(command);
        setStatus("curl command copied (API key placeholder).");
      } catch (_) {
        setStatus("Clipboard unavailable; select the command manually.");
      }
    });
  }
})();

/* AdMax fallback: show a gentle note only when the ad never loads */
(function () {
  var slots = document.querySelectorAll(".admax-slot");
  if (!slots.length) return;
  function hasAd(slot) {
    var kids = slot.children;
    for (var i = 0; i < kids.length; i++) {
      var el = kids[i];
      if (el.tagName === "SCRIPT") continue;
      if (el.classList && el.classList.contains("admax-fallback")) continue;
      if (el.offsetHeight > 0) return true;
      if (el.querySelector && el.querySelector("iframe,img,ins,object,embed,video")) return true;
    }
    return false;
  }
  function syncSlot(slot) {
    var fb = slot.querySelector(".admax-fallback");
    if (fb && hasAd(slot) && fb.style.display !== "none") fb.style.display = "none";
  }
  slots.forEach(function (slot) {
    if (!slot.querySelector(".admax-fallback")) return;
    new MutationObserver(function () { syncSlot(slot); }).observe(slot, { childList: true, subtree: true, attributes: true });
    syncSlot(slot);
  });
  var elapsed = 0;
  var timer = setInterval(function () {
    elapsed += 3000;
    slots.forEach(function (slot) {
      var fb = slot.querySelector(".admax-fallback");
      if (!fb) return;
      if (hasAd(slot)) {
        if (fb.style.display !== "none") fb.style.display = "none";
      } else if (elapsed >= 21000) {
        if (fb.style.display !== "block") fb.style.display = "block";
      }
    });
    if (elapsed >= 180000) clearInterval(timer);
  }, 3000);
})();
