// 画面確認用のローカルHTTPサーバー。127.0.0.1 だけで待ち受け、指定フォルダー内のファイルだけを返す。
// 使い方：node tools/serve.mjs <フォルダー> [ポート=8765]
import { createServer } from "node:http";
import { readFile, realpath } from "node:fs/promises";
import path from "node:path";

const TYPES = {
  ".html": "text/html; charset=utf-8",
  ".css": "text/css; charset=utf-8",
  ".mjs": "text/javascript; charset=utf-8",
  ".wasm": "application/wasm",
  ".bin": "application/octet-stream",
};

const [directory, portText = "8765"] = process.argv.slice(2);
const port = Number(portText);
if (!directory || !Number.isInteger(port) || port < 0 || port > 65535) {
  console.error("usage: node tools/serve.mjs <directory> [port]");
  process.exit(2);
}
const root = await realpath(directory);

const server = createServer(async (request, response) => {
  const reply = (status, headers = {}, body = "") => {
    response.writeHead(status, {
      "Cache-Control": "no-store",
      "X-Content-Type-Options": "nosniff",
      ...headers,
    });
    response.end(request.method === "HEAD" ? undefined : body);
  };
  if (request.method !== "GET" && request.method !== "HEAD") {
    return reply(405, { Allow: "GET, HEAD" });
  }
  try {
    const name = decodeURIComponent(new URL(request.url, "http://127.0.0.1").pathname);
    const file = await realpath(path.join(root, name === "/" ? "index.html" : name));
    const type = TYPES[path.extname(file)];
    if (!file.startsWith(root + path.sep) || !type) return reply(404);
    return reply(200, { "Content-Type": type }, await readFile(file));
  } catch {
    return reply(404);
  }
});
server.on("error", (error) => {
  console.error(`起動できません：${error.message}`);
  process.exit(1);
});
server.listen(port, "127.0.0.1", () => {
  console.log(`http://127.0.0.1:${server.address().port}/`);
});
