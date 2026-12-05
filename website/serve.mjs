import fs from "node:fs";
import http from "node:http";
import path from "node:path";
import { fileURLToPath } from "node:url";

const root = path.dirname(fileURLToPath(import.meta.url));
const dist = path.join(root, "dist");
const port = Number(process.env.PORT || 4173);

const types = {
  ".html": "text/html; charset=utf-8",
  ".css": "text/css; charset=utf-8",
  ".js": "text/javascript; charset=utf-8",
  ".png": "image/png",
  ".svg": "image/svg+xml",
  ".ico": "image/x-icon",
  ".xml": "application/xml; charset=utf-8",
  ".txt": "text/plain; charset=utf-8",
  ".json": "application/json; charset=utf-8",
};

const server = http.createServer((request, response) => {
  const urlPath = decodeURIComponent((request.url || "/").split("?")[0]);
  let target = path.join(dist, urlPath.replace(/^\/+/, ""));
  if (urlPath.endsWith("/")) target = path.join(target, "index.html");
  if (!target.startsWith(dist)) {
    response.writeHead(403).end("forbidden");
    return;
  }
  if (!fs.existsSync(target) || fs.statSync(target).isDirectory()) {
    const notFound = urlPath.startsWith("/ja/")
      ? path.join(dist, "ja", "404.html")
      : path.join(dist, "404.html");
    response.writeHead(404, { "Content-Type": types[".html"] });
    response.end(fs.readFileSync(notFound));
    return;
  }
  response.writeHead(200, {
    "Content-Type": types[path.extname(target)] || "application/octet-stream",
  });
  response.end(fs.readFileSync(target));
});

server.listen(port, "127.0.0.1", () => {
  console.log(`NEXUS website preview: http://127.0.0.1:${port}/`);
});
