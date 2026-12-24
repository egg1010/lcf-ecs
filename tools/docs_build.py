#!/usr/bin/env python3
# docs_build.py - 将 usage/docs_src 下的 Markdown 编译为 usage 前端使用的 JS 数据文件
# 用法：
#   python tools/docs_build.py          生成并写入 usage/data
#   python tools/docs_build.py --check  仅校验内容与生成物是否最新（不写文件）

import json
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
SRC_DIR = ROOT / "usage" / "docs_src"
OUT_DIR = ROOT / "usage" / "data"
INDEX_JSON = ROOT / "AI_CODE_INDEX.json"

BANDS = ("api", "config", "modules")
BAND_META = {
    "api": {
        "zh": "库接口",
        "en": "Library API",
        "desc_zh": "ECS、反射、序列化与多线程四个核心库的接口与使用指南。",
        "desc_en": "Interfaces and usage guides for ECS, Reflection, Serialization, and Thread.",
    },
    "config": {
        "zh": "宏配置",
        "en": "Configuration",
        "desc_zh": "include/config/ 下可调整编译行为的公开配置宏。",
        "desc_en": "Public configuration macros in include/config/ that adjust build-time behavior.",
    },
    "modules": {
        "zh": "模块接口",
        "en": "Module Interfaces",
        "desc_zh": "part/ 下可独立使用的容器、内存分配器、算法与通用工具。",
        "desc_en": "Standalone containers, allocators, algorithms, and utilities under part/.",
    },
}

GROUP_ORDER = [
    "start", "ecs", "reflection", "serialization", "thread",
    "config",
    "allocators", "containers", "algorithms", "codec", "log", "resource",
    "time", "tools", "type", "utf8",
]


def parse_frontmatter(text, path):
    m = re.match(r"^---\n(.*?)\n---\n?(.*)$", text, re.S)
    if not m:
        raise ValueError(f"{path}: 缺少 frontmatter")
    meta = {}
    for line in m.group(1).splitlines():
        if not line.strip():
            continue
        if ":" not in line:
            raise ValueError(f"{path}: frontmatter 行格式错误: {line}")
        key, value = line.split(":", 1)
        key = key.strip()
        value = value.strip()
        if value.startswith('"') and value.endswith('"'):
            value = json.loads(value)
        elif re.fullmatch(r"-?\d+", value):
            value = int(value)
        meta[key] = value
    return meta, m.group(2).strip()


def slug_heading(text):
    text = re.sub(r"`", "", text)
    text = re.sub(r"<[^>]+>", "", text)
    base = re.sub(r"[^0-9A-Za-z_一-鿿]+", "-", text).strip("-").lower()
    return base or "sec"


def extract_headings(body):
    headings = []
    seen = set()
    in_code = False
    fence_lang = ""
    for line in body.splitlines():
        s = line.strip()
        if s.startswith("```"):
            if not in_code:
                fence_lang = s[3:].strip()
            in_code = not in_code
            continue
        if in_code:
            continue
        m = re.match(r"^(#{2,4})\s+(.+?)\s*$", line)
        if m:
            level = len(m.group(1))
            title = re.sub(r"`", "", m.group(2)).strip()
            slug = slug_heading(m.group(2))
            n = 2
            base_slug = slug
            while slug in seen:
                slug = f"{base_slug}-{n}"
                n += 1
            seen.add(slug)
            headings.append({"level": level, "title": title, "id": slug})
    return headings


def plain_text(body):
    code_chunks = []
    def _stash_code(m):
        code_chunks.append(m.group(1))
        return f" ZZCODE{len(code_chunks) - 1}ZZ "
    text = re.sub(r"`([^`]*)`", _stash_code, body)
    code_fences = re.findall(r"```[^\n]*\n(.*?)```", text, flags=re.S)
    text = re.sub(r"```[^\n]*\n.*?```", " ", text, flags=re.S)
    text = re.sub(r"^\s*\|?[\s\-:|]+\|[\s\-:|]*$", " ", text, flags=re.M)
    text = re.sub(r"\[([^\]]*)\]\([^)]*\)", r"\1", text)
    text = re.sub(r"^\s*#{1,6}\s+", "", text, flags=re.M)
    text = re.sub(r"^\s*>\s?", "", text, flags=re.M)
    text = re.sub(r"^\s*([-*+]|\d+\.)\s+", "", text, flags=re.M)
    text = text.replace("**", "")
    text = text.replace("|", " ")
    text = re.sub(r"\s+", " ", text).strip()
    for i, chunk in enumerate(code_chunks):
        text = text.replace(f" ZZCODE{i}ZZ ", f" {chunk} ")
    for fence in code_fences:
        clean_lines = [ln for ln in fence.splitlines() if not ln.strip().startswith("#include")]
        text += " " + " ".join(clean_lines)
    text = re.sub(r"\s+", " ", text).strip()
    return text[:24000]


def strip_inline_code_and_fences(body):
    lines = []
    in_code = False
    for line in body.splitlines():
        if line.strip().startswith("```"):
            in_code = not in_code
            continue
        if in_code:
            continue
        line = re.sub(r"`[^`]*`", "", line)
        lines.append(line)
    return "\n".join(lines)


FORBIDDEN_HEADING_RE = re.compile(r"(性能优化|优化建议|编译方法|如何编译|编译教程|^编译$|^Build$|^Compilation$|^Performance Optimization)")


def validate(pages_by_lang):
    errors = []
    for lang in ("zh", "en"):
        pages = pages_by_lang[lang]
        ids = set(pages.keys())
        for key, page in pages.items():
            meta = page["meta"]
            body = page["body"]
            band = meta["band"]
            group = meta["group"]
            rel = f"{lang}/{band}/{group}/{key}"
            if band not in BANDS:
                errors.append(f"{rel}: band 必须为 api/config/modules")
            if not meta.get("group"):
                errors.append(f"{rel}: 缺少 group")
            header = meta.get("header", "")
            if header:
                for token in header.split():
                    if not (ROOT / "include" / token).exists():
                        errors.append(f"{rel}: header 指向不存在的头文件 '{token}'")
            if len(body) < 250:
                errors.append(f"{rel}: 内容过短，疑似未完成的页面")
            for token in ("detail::", "TODO", "见签名", "待补充"):
                if token in strip_inline_code_and_fences(body):
                    errors.append(f"{rel}: 出现不允许的符号或占位文本 {token}")
            for h in page["headings"]:
                if FORBIDDEN_HEADING_RE.search(h["title"]):
                    errors.append(f"{rel}: 标题违反文档规范（机制/性能/编译内容）: {h['title']}")
            prose = strip_inline_code_and_fences(body)
            for lm in re.finditer(r"\[[^\]]*\]\(([^)\s]+)\)", prose):
                target = lm.group(1).strip()
                if target.startswith(("http://", "https://", "#", "mailto:")):
                    continue
                tid = target[:-3] if target.endswith(".md") else target
                if tid.startswith("api/") or tid.startswith("modules/"):
                    tid = tid.split("/")[-1]
                if tid not in ids:
                    errors.append(f"{rel}: 内部链接指向不存在的页面 '{target}'")
            # 页内 #anchor 链接校验：片段必须对应该页某个标题 slug
            valid_slugs = {h["id"] for h in page["headings"]}
            in_cb = False
            for line in body.splitlines():
                s = line.strip()
                if s.startswith("```"):
                    in_cb = not in_cb
                    continue
                if in_cb:
                    continue
                line_no_code = re.sub(r"`[^`]*`", "", line)
                for am in re.finditer(r"\[[^\]]*\]\((#[^)]*)\)", line_no_code):
                    frag = am.group(1)[1:]
                    if frag and frag not in valid_slugs:
                        errors.append(f"{rel}: 页内锚点不存在 '#{frag}'")
        # 规范结构：上部库接口 / 中部宏配置 / 下部模块接口
        for band in BANDS:
            band_pages = [p for p in pages.values() if p["meta"]["band"] == band]
            if not band_pages:
                errors.append(f"{lang}: band {band} 为空，违反三段式结构")
        if pages.get("quickstart", {}).get("meta", {}).get("band") != "api":
            errors.append(f"{lang}: quickstart 必须属于库接口 band")
        if pages.get("config", {}).get("meta", {}).get("band") != "config":
            errors.append(f"{lang}: config 宏配置页必须属于 config band")

    zh_ids = set(pages_by_lang["zh"].keys())
    en_ids = set(pages_by_lang["en"].keys())
    if zh_ids != en_ids:
        errors.append(f"中英文页面集合不一致: only_zh={sorted(zh_ids - en_ids)}, only_en={sorted(en_ids - zh_ids)}")

    # AI 索引规范检查
    if not INDEX_JSON.exists():
        errors.append("缺少根目录 AI_CODE_INDEX.json")
    else:
        try:
            idx = json.loads(INDEX_JSON.read_text(encoding="utf-8"))
            listed = set()
            for s in idx.get("series", []):
                for f in s.get("files", []):
                    listed.add(f.get("path", ""))
            missing_disk = [p for p in sorted(listed) if p and not (ROOT / p).exists()]
            if missing_disk:
                errors.append(f"AI_CODE_INDEX.json 引用了不存在的文件: {missing_disk[:10]}")
            hpps = {p.relative_to(ROOT).as_posix() for p in (ROOT / "include").rglob("*.hpp")}
            uncovered = sorted(hpps - listed)
            if uncovered:
                errors.append(f"AI_CODE_INDEX.json 未收录以下公开头文件: {uncovered[:20]}")
        except Exception as exc:
            errors.append(f"AI_CODE_INDEX.json 解析失败: {exc}")
    return errors


def load_pages():
    pages_by_lang = {"zh": {}, "en": {}}
    for lang in ("zh", "en"):
        lang_dir = SRC_DIR / lang
        if not lang_dir.exists():
            raise SystemExit(f"缺少目录 {lang_dir}")
        for md in sorted(lang_dir.rglob("*.md")):
            rel = md.relative_to(lang_dir)
            band = rel.parts[0]
            group = rel.parts[1]
            doc_id = rel.stem
            meta, body = parse_frontmatter(md.read_text(encoding="utf-8"), md)
            meta["band"] = meta.get("band", band)
            meta["group"] = meta.get("group", group)
            meta["id"] = doc_id
            headings = extract_headings(body)
            pages_by_lang[lang][doc_id] = {
                "meta": meta,
                "body": body,
                "headings": headings,
                "plain": plain_text(body),
                "rel": rel.as_posix(),
            }
    return pages_by_lang


def build_manifest(pages_by_lang, lang):
    pages = pages_by_lang[lang]
    groups = []
    groups_map = {}
    for p in pages.values():
        m = p["meta"]
        gkey = (m["band"], m["group"])
        if gkey not in groups_map:
            sample = pages_by_lang[lang][m["id"]]["meta"]
            ginfo = {
                "band": m["band"],
                "group": m["group"],
                "title_zh": sample.get("group_title", m["group"]),
                "title_en": sample.get("group_title_en", m["group"]),
                "pages": [],
            }
            groups_map[gkey] = ginfo
            groups.append(ginfo)
    group_order_idx = {g: i for i, g in enumerate(GROUP_ORDER)}
    groups.sort(key=lambda g: (BANDS.index(g["band"]), group_order_idx.get(g["group"], 99), g["group"]))

    pages_list = []
    for g in groups:
        gpages = [p for p in pages.values() if p["meta"]["band"] == g["band"] and p["meta"]["group"] == g["group"]]
        gpages.sort(key=lambda p: (p["meta"].get("order", 0), p["meta"]["id"]))
        for p in gpages:
            m = p["meta"]
            entry = {
                "id": m["id"],
                "band": m["band"],
                "group": m["group"],
                "title": m["title"],
                "icon": m.get("icon", ""),
                "header": m.get("header", ""),
                "order": m.get("order", 0),
                "file": f"data/pages/{lang}/{m['band']}/{m['group']}/{m['id']}.js",
                "headings": p["headings"],
            }
            g["pages"].append({"id": m["id"], "title": m["title"], "icon": m.get("icon", "")})
            pages_list.append(entry)

    bands = []
    for b in BANDS:
        bm = BAND_META[b]
        bands.append({
            "id": b,
            "title": bm["zh"] if lang == "zh" else bm["en"],
            "desc": bm["desc_zh"] if lang == "zh" else bm["desc_en"],
        })

    return {"lang": lang, "bands": bands, "groups": groups, "pages": pages_list}


def build_outputs(pages_by_lang):
    outputs = {}
    for lang in ("zh", "en"):
        manifest = build_manifest(pages_by_lang, lang)
        outputs[f"manifest_{lang}.js"] = (
            "window.LCF_MANIFEST = window.LCF_MANIFEST || {};\n"
            f"window.LCF_MANIFEST.{lang} = {json.dumps(manifest, ensure_ascii=False)};\n"
        )
        search_items = []
        for entry in manifest["pages"]:
            p = pages_by_lang[lang][entry["id"]]
            search_items.append({
                "id": entry["id"],
                "title": entry["title"],
                "band": entry["band"],
                "group": entry["group"],
                "text": p["plain"],
            })
        outputs[f"search_{lang}.js"] = (
            "window.LCF_SEARCH = window.LCF_SEARCH || {};\n"
            f"window.LCF_SEARCH.{lang} = {json.dumps(search_items, ensure_ascii=False)};\n"
        )
        for entry in manifest["pages"]:
            rel_path = f"pages/{lang}/{entry['band']}/{entry['group']}/{entry['id']}.js"
            payload = {
                "id": entry["id"],
                "lang": lang,
                "title": entry["title"],
                "band": entry["band"],
                "group": entry["group"],
                "header": entry.get("header", ""),
                "headings": entry["headings"],
                "markdown": pages_by_lang[lang][entry["id"]]["body"],
            }
            outputs[rel_path] = (
                "window.LCF_PAGES = window.LCF_PAGES || {};\n"
                f"window.LCF_PAGES[{json.dumps(f'{lang}/{entry['id']}')}] = {json.dumps(payload, ensure_ascii=False)};\n"
            )
    return outputs


def main():
    check_only = "--check" in sys.argv[1:]
    pages_by_lang = load_pages()
    errors = validate(pages_by_lang)
    outputs = build_outputs(pages_by_lang)

    if check_only:
        diffs = []
        for rel, content in outputs.items():
            fp = OUT_DIR / rel
            if not fp.exists() or fp.read_text(encoding="utf-8") != content:
                diffs.append(rel)
        expected = {f"{rel}".replace("\\", "/") for rel in outputs}
        if OUT_DIR.exists():
            for fp in OUT_DIR.rglob("*.js"):
                rel = fp.relative_to(OUT_DIR).as_posix()
                if rel not in expected:
                    diffs.append(f"多余文件: {rel}")
        if diffs:
            errors.append(f"usage/data 与 usage/docs_src 不同步（{len(diffs)} 项），请运行 python tools/docs_build.py：{diffs[:8]}")
        if errors:
            print(f"docs_build --check 失败 ({len(errors)} 个问题):")
            for e in errors:
                print("  -", e)
            return 1
        total = sum(len(pages_by_lang[lang]) for lang in ("zh", "en"))
        print(f"docs_build --check OK ({total} pages, {len(outputs)} generated files)")
        return 0

    if errors:
        print("内容校验未通过，未写入生成文件:")
        for e in errors:
            print("  -", e)
        return 1

    if OUT_DIR.exists():
        for fp in OUT_DIR.rglob("*.js"):
            fp.unlink()
        for d in sorted(OUT_DIR.rglob("*"), key=lambda p: len(p.parts), reverse=True):
            if d.is_dir():
                try:
                    d.rmdir()
                except OSError:
                    pass

    for rel, content in outputs.items():
        fp = OUT_DIR / rel
        fp.parent.mkdir(parents=True, exist_ok=True)
        fp.write_text(content, encoding="utf-8")

    manifest_summary = {
        "structure": ["api (上部库接口)", "config (中部宏配置)", "modules (下部模块接口)"],
        "page_count_per_lang": len(pages_by_lang["zh"]),
        "zh": manifest_summary_for_lang(pages_by_lang, "zh"),
        "en": manifest_summary_for_lang(pages_by_lang, "en"),
    }
    (SRC_DIR / "manifest.json").write_text(json.dumps(manifest_summary, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    print(f"docs_build 已生成 {len(outputs)} 个文件到 usage/data/（中英各 {len(pages_by_lang['zh'])} 页）")
    return 0


def manifest_summary_for_lang(pages_by_lang, lang):
    pages = pages_by_lang[lang]
    return {
        "api": sorted(k for k, p in pages.items() if p["meta"]["band"] == "api"),
        "config": sorted(k for k, p in pages.items() if p["meta"]["band"] == "config"),
        "modules": sorted(k for k, p in pages.items() if p["meta"]["band"] == "modules"),
    }


if __name__ == "__main__":
    sys.exit(main())
