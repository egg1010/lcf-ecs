(function () {
  "use strict";

  function escapeHtml(s) {
    return String(s)
      .replace(/&/g, "&amp;")
      .replace(/</g, "&lt;")
      .replace(/>/g, "&gt;")
      .replace(/"/g, "&quot;");
  }

  const KEYWORDS = new Set([
    "alignas", "alignof", "asm", "auto", "bool", "break", "case", "catch", "char", "char8_t",
    "char16_t", "char32_t", "class", "co_await", "co_return", "co_yield", "concept", "const",
    "consteval", "constexpr", "constinit", "const_cast", "continue", "default", "delete", "do",
    "double", "dynamic_cast", "else", "enum", "explicit", "export", "extern", "false", "float",
    "for", "friend", "goto", "if", "inline", "int", "long", "mutable", "namespace", "new",
    "noexcept", "nullptr", "operator", "private", "protected", "public", "register",
    "reinterpret_cast", "requires", "return", "short", "signed", "sizeof", "static",
    "static_assert", "static_cast", "struct", "switch", "template", "this", "thread_local",
    "throw", "true", "try", "typedef", "typeid", "typename", "union", "unsigned", "using",
    "virtual", "void", "volatile", "wchar_t", "while"
  ]);

  const TYPE_WORDS = new Set([
    "size_t", "ptrdiff_t", "uint8_t", "uint16_t", "uint32_t", "uint64_t", "int8_t", "int16_t",
    "int32_t", "int64_t", "uintptr_t", "intptr_t", "max_align_t", "nullptr_t", "byte",
    "FILE", "string", "wstring", "u8string", "string_view", "wstring_view", "vector", "array",
    "span", "tuple", "pair", "optional", "variant", "unique_ptr", "shared_ptr", "weak_ptr",
    "atomic", "atomic_bool", "atomic_int", "mutex", "recursive_mutex", "lock_guard", "unique_lock",
    "condition_variable", "thread", "jthread", "function", "map", "unordered_map", "set",
    "unordered_set", "deque", "list", "queue", "priority_queue", "stack", "bitset", "initializer_list",
    "type_info", "type_index", "source_location", "coroutine_handle", "allocator", "type_traits",
    "ratio", "chrono", "duration", "time_point", "memory_order", "strong_ordering", "span"
  ]);

  const KNOWN_NAMESPACES = new Set(["std", "ecs", "reflect", "thread", "serialize", "msg", "part"]);

  const TOKEN_RE = new RegExp([
    "(\\/\\/[^\\n]*|\\/\\*[\\s\\S]*?\\*\\/)",
    "((?:u8|u|U|L)?R\"([A-Za-z0-9_]{0,16})\\([\\s\\S]*?\\)\\3\")",
    "((?:u8|u|U|L)?\"(?:\\\\.|[^\"\\\\\\n])*\"|(?:u8|u|U|L)?'(?:\\\\.|[^'\\\\\\n])')",
    "(^[ \\t]*#[^\\n]*(?:\\\\\\n[^\\n]*)*)",
    "(\\[\\[[\\s\\S]*?\\]\\])",
    "(?<![A-Za-z0-9_])((?:0[xX][0-9a-fA-F]+(?:\\.[0-9a-fA-F]*)?(?:[pP][+-]?\\d+)?|0[bB][01]+|(?:\\d[\\d']*)(?:\\.[\\d']*)?(?:[eE][+-]?\\d+)?)(?:ull|llu|ul|lu|ll|u|l|f|z|uz|sz|i64)?)(?![A-Za-z0-9_'])",
    "\\b([A-Za-z_]\\w*(?:::[A-Za-z_]\\w*)*)"
  ].join("|"), "gm");

  function isKnownType(bare) {
    if (TYPE_WORDS.has(bare) || TYPE_WORDS.has(bare.replace(/^u/, "i"))) {
      return true;
    }
    return /^(?:u?int(?:8|16|32|64)_t|size_t|ptrdiff_t)$/.test(bare);
  }

  function highlightWord(word, after, prevChunk) {
    if (KEYWORDS.has(word)) {
      return '<span class="tk-kw">' + escapeHtml(word) + "</span>";
    }
    const bare = word.split("::").pop();
    if (isKnownType(bare) || word.startsWith("std::")) {
      return '<span class="tk-type">' + escapeHtml(word) + "</span>";
    }

    const trimAfter = after.trimStart();
    const trimmedPrev = prevChunk.trimEnd();
    const prev = trimmedPrev.slice(-1);
    const prevWm = trimmedPrev.match(/([A-Za-z_]\w*)$/);
    const prevW = prevWm ? prevWm[1] : "";
    const afterMember = prev === "." || prev === ">" || prev === ":" || prev === "&" && /->$/.test(trimmedPrev.slice(-3));

    const badPrevWord = prevW === "return" || prevW === "co_return" || prevW === "case" || prevW === "throw" || prevW === "goto" || prevW === "delete";
    const declMatch = !afterMember && !badPrevWord &&
      /^\s*(?:(?:const|volatile)\s*)?[&*]*\s*[A-Za-z_]\w*\s*(?:[=;{(),\[:]|$)/.test(after) &&
      !/^(?:if|for|while|switch|catch|return)$/.test(bare);
    const bracedType = trimAfter.startsWith("{") && prev !== ">" && prev !== "*" && prev !== "&" && prev !== ")" && prev !== "]" && prevW !== "return" &&
      !/^[a-z]{1,2}$/.test(bare);
    const templType = trimAfter.startsWith("<") && (word.includes("::") || isKnownType(bare) || /^[A-Z]/.test(bare));
    const pascalType = !afterMember && /^[A-Z][A-Za-z0-9_]*$/.test(bare);

    if (declMatch || templType || bracedType || pascalType) {
      return '<span class="tk-type">' + escapeHtml(word) + "</span>";
    }
    const memberTemplateCall = trimAfter.startsWith("<") && prev === "." && /^<[^;\n]*>\s*\(/.test(after);
    if ((trimAfter.startsWith("(") || memberTemplateCall) && !/^[a-z]{1,2}$/.test(bare)) {
      return '<span class="tk-fn">' + escapeHtml(word) + "</span>";
    }
    return escapeHtml(word);
  }

  function highlightCpp(code) {
    let out = "";
    let last = 0;
    let m;
    TOKEN_RE.lastIndex = 0;
    while ((m = TOKEN_RE.exec(code)) !== null) {
      out += escapeHtml(code.slice(last, m.index));
      if (m[1]) {
        out += '<span class="tk-cmt">' + escapeHtml(m[1]) + "</span>";
      } else if (m[2]) {
        out += '<span class="tk-str">' + escapeHtml(m[2]) + "</span>";
      } else if (m[4]) {
        out += '<span class="tk-str">' + escapeHtml(m[4]) + "</span>";
      } else if (m[5]) {
        out += '<span class="tk-pre">' + escapeHtml(m[5]) + "</span>";
      } else if (m[6]) {
        out += '<span class="tk-attr">' + escapeHtml(m[6]) + "</span>";
      } else if (m[7]) {
        out += '<span class="tk-num">' + escapeHtml(m[7]) + "</span>";
      } else if (m[8]) {
        out += highlightWord(m[8], code.slice(TOKEN_RE.lastIndex, TOKEN_RE.lastIndex + 64), code.slice(last, m.index));
      }
      last = TOKEN_RE.lastIndex;
    }
    out += escapeHtml(code.slice(last));
    return out;
  }

  function slugHeading(raw) {
    let text = String(raw).replace(/`/g, "").replace(/<[^>]+>/g, "");
    text = text.replace(/[^0-9A-Za-z_一-鿿]+/g, "-").replace(/^-+|-+$/g, "").toLowerCase();
    return text || "sec";
  }

  function makeSlugger() {
    const seen = new Set();
    return function (raw) {
      let slug = slugHeading(raw);
      let n = 2;
      const base = slug;
      while (seen.has(slug)) {
        slug = base + "-" + n;
        n++;
      }
      seen.add(slug);
      return slug;
    };
  }

  function splitTableRow(line) {
    let s = line.trim();
    if (s.startsWith("|")) s = s.slice(1);
    if (s.endsWith("|")) s = s.slice(0, -1);
    const cells = [];
    let cur = "";
    let inCode = false;
    for (let i = 0; i < s.length; i++) {
      const ch = s[i];
      if (ch === "`") inCode = !inCode;
      if (ch === "|" && !inCode) {
        cells.push(cur.trim());
        cur = "";
      } else {
        cur += ch;
      }
    }
    cells.push(cur.trim());
    return cells;
  }

  function isTableSep(line) {
    return /^\s*\|?[\s:|-]+\|[\s:|-]*$/.test(line) && line.indexOf("-") !== -1;
  }

  function render(markdown, options) {
    options = options || {};
    const lang = options.lang || "zh";
    const validIds = options.validIds || null;
    const docBase = options.docBase || null;
    const slugger = makeSlugger();
    const lines = String(markdown || "").replace(/\r\n/g, "\n").split("\n");
    const out = [];
    const toc = [];
    let i = 0;

    function inline(text) {
      const codes = [];
      let s = text.replace(/`([^`]+)`/g, function (_, c) {
        codes.push('<code>' + escapeHtml(c) + "</code>");
        return "\x00IC" + (codes.length - 1) + "\x00";
      });
      s = escapeHtml(s);
      // Links: [text](href)
      s = s.replace(/\[([^\]]+)\]\(([^)\s]+)\)/g, function (_, label, href) {
        let url = href;
        let extra = "";
        if (/^(https?:|mailto:)/.test(href)) {
          extra = ' target="_blank" rel="noopener noreferrer"';
          return '<a href="' + escapeHtml(url) + '"' + extra + ">" + label + "</a>";
        }
        if (href.startsWith("#")) {
          const frag = href.slice(1);
          return '<a href="#' + escapeHtml(frag) + '" class="anchor-link" data-anchor="' + escapeHtml(frag) + '">' + label + "</a>";
        }
        // page id link, optionally page#anchor
        let pageId = href.replace(/\.md$/, "");
        let frag = "";
        const hashIdx = pageId.indexOf("#");
        if (hashIdx !== -1) {
          frag = pageId.slice(hashIdx + 1);
          pageId = pageId.slice(0, hashIdx);
        }
        if (pageId.startsWith("api/") || pageId.startsWith("modules/") || pageId.startsWith("config/")) {
          pageId = pageId.split("/").pop();
        }
        const exists = validIds ? validIds.has(pageId) : true;
        if (exists) {
          let target = "#/" + lang + "/doc/" + encodeURIComponent(pageId);
          if (frag) target += "?a=" + encodeURIComponent(frag);
          return '<a href="' + target + '" class="doc-link">' + label + "</a>";
        }
        return label;
      });
      s = s.replace(/\*\*([^*]+)\*\*/g, "<strong>$1</strong>");
      s = s.replace(/(^|[^*\w])\*([^*\s][^*]*?)\*/g, "$1<em>$2</em>");
      for (let k = 0; k < codes.length; k++) {
        s = s.split("\x00IC" + k + "\x00").join(codes[k]);
      }
      return s;
    }

    function renderList(startIdx, baseIndent) {
      const items = [];
      let firstOrdered = null;
      let idx = startIdx;
      while (idx < lines.length) {
        const line = lines[idx];
        if (!line.trim()) {
          let look = idx + 1;
          while (look < lines.length && !lines[look].trim()) look++;
          const next = lines[look] || "";
          const mNext = /^(\s*)([-*+]|\d+\.)\s+(.*)$/.exec(next);
          if (mNext && mNext[1].length >= baseIndent) {
            idx = look;
            continue;
          }
          break;
        }
        const m = /^(\s*)([-*+]|\d+\.)\s+(.*)$/.exec(line);
        if (!m || m[1].length < baseIndent) break;
        const indent = m[1].length;
        const marker = m[2];
        const ordered = /\d+\./.test(marker);
        if (indent === baseIndent && firstOrdered === null) firstOrdered = ordered;
        if (indent === baseIndent && ordered !== firstOrdered) break;

        const parts = [m[3]];
        idx++;
        while (idx < lines.length) {
          const sub = lines[idx];
          if (!sub.trim()) break;
          const ms = /^(\s*)([-*+]|\d+\.)\s+/.exec(sub);
          if (ms && ms[1].length <= indent) break;
          const mCont = /^(\s+)(.*)$/.exec(sub);
          if (mCont && mCont[1].length > indent && !(ms && ms[1].length > indent)) {
            parts.push(mCont[2].trim());
            idx++;
          } else {
            break;
          }
        }
        items.push({ indent: indent, ordered: ordered, text: parts.join(" ") });
      }

      function buildLevel(pos, levelIndent, orderedFlag) {
        const tag = orderedFlag ? "ol" : "ul";
        let html = "<" + tag + ">";
        while (pos < items.length) {
          const it = items[pos];
          if (it.indent < levelIndent) break;
          if (it.indent > levelIndent) {
            html = html.replace(/<\/li>$/, "");
            const sub = buildLevel(pos, it.indent, it.ordered);
            html += sub.html + "</li>";
            pos = sub.pos;
            continue;
          }
          if (it.ordered !== orderedFlag) break;
          html += "<li>" + inline(it.text) + "</li>";
          pos++;
        }
        html += "</" + tag + ">";
        return { html: html, pos: pos };
      }

      if (items.length === 0) return { html: "", pos: Math.max(startIdx + 1, idx) };
      const built = buildLevel(0, baseIndent, items[0].ordered);
      return { html: built.html, pos: Math.max(startIdx + 1, idx) };
    }

    while (i < lines.length) {
      const line = lines[i];
      if (!line.trim()) {
        i++;
        continue;
      }

      // Fenced code block
      const fence = /^\s*```([^\s`]*)\s*$/.exec(line);
      if (fence) {
        const flang = fence[1] || "cpp";
        const buf = [];
        i++;
        while (i < lines.length && !/^\s*```\s*$/.test(lines[i])) {
          buf.push(lines[i]);
          i++;
        }
        i++;
        const raw = buf.join("\n");
        const bodyHtml = flang === "cpp" || flang === "c++" || flang === "" ? highlightCpp(raw) : escapeHtml(raw);
        out.push(
          '<div class="md-code"><div class="md-code-bar"><span class="md-code-lang">' +
            escapeHtml(flang === "cpp" || flang === "c++" ? "C++20" : flang) +
            '</span><button type="button" class="md-copy" data-copy="1"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"><rect x="9" y="9" width="11" height="11" rx="2"/><path d="M5 15V5a2 2 0 012-2h10"/></svg><span>' +
            (lang === "zh" ? "复制" : "Copy") +
            "</span></button></div><pre class=\"code-body\"><code>" +
            bodyHtml +
            "</code></pre></div>"
        );
        continue;
      }

      // Heading
      const hm = /^(#{1,4})\s+(.+?)\s*$/.exec(line);
      if (hm) {
        const level = Math.max(2, hm[1].length);
        const rawTitle = hm[2].replace(/`([^`]+)`/g, "$1");
        const id = slugger(hm[2]);
        const tag = "h" + level;
        if (level <= 3) toc.push({ level: level, title: rawTitle, id: id });
        out.push("<" + tag + ' id="' + escapeHtml(id) + '">' + inline(hm[2]) + "</" + tag + ">");
        i++;
        continue;
      }

      // Horizontal rule
      if (/^\s*(---+|\*\*\*+)\s*$/.test(line)) {
        i++;
        continue;
      }

      // Blockquote
      if (/^\s*>/.test(line)) {
        const qLines = [];
        while (i < lines.length && /^\s*>/.test(lines[i])) {
          qLines.push(lines[i].replace(/^\s*>\s?/, ""));
          i++;
        }
        const joined = qLines.join(" ");
        const isNote = /^(\*\*)?(注|注意|Note|Warning)/i.test(joined) ? " is-note" : "";
        const qHtml = qLines
          .map(function (q) { return "<p>" + inline(q) + "</p>"; })
          .join("");
        out.push(isNote ? '<blockquote class="is-note">' + qHtml + "</blockquote>" : "<blockquote>" + qHtml + "</blockquote>");
        continue;
      }

      // Table
      if (line.indexOf("|") !== -1 && i + 1 < lines.length && isTableSep(lines[i + 1])) {
        const headers = splitTableRow(line);
        i += 2;
        const rows = [];
        while (i < lines.length && lines[i].indexOf("|") !== -1 && lines[i].trim()) {
          rows.push(splitTableRow(lines[i]));
          i++;
        }
        let t = '<div class="table-wrap"><table><thead><tr>';
        headers.forEach(function (h) { t += "<th>" + inline(h) + "</th>"; });
        t += "</tr></thead><tbody>";
        rows.forEach(function (r) {
          t += "<tr>";
          headers.forEach(function (_, ci) {
            t += "<td>" + inline(r[ci] !== undefined ? r[ci] : "") + "</td>";
          });
          t += "</tr>";
        });
        t += "</tbody></table></div>";
        out.push(t);
        continue;
      }

      // List
      const lm = /^(\s*)([-*+]|\d+\.)\s+/.exec(line);
      if (lm) {
        const built = renderList(i, lm[1].length);
        out.push(built.html);
        i = built.pos;
        continue;
      }

      // Paragraph
      const pLines = [line.trim()];
      i++;
      while (i < lines.length && lines[i].trim() && !/^(#{1,4}\s|```|\s*>|\s*([-*+]|\d+\.)\s)/.test(lines[i])) {
        if (lines[i].indexOf("|") !== -1 && i + 1 < lines.length && isTableSep(lines[i + 1])) break;
        pLines.push(lines[i].trim());
        i++;
      }
      out.push("<p>" + inline(pLines.join(" ")) + "</p>");
    }

    return { html: out.join("\n"), toc: toc };
  }

  window.LCF_MD = {
    render: render,
    highlightCpp: highlightCpp,
    escapeHtml: escapeHtml
  };
})();
