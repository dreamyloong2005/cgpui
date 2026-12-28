"""Cascade-only front end for static HTML fixtures. No CSS layout measurements."""
import html
import json
from pathlib import Path
import re
import subprocess
import tempfile

from . import cascade_fonts
from .cascade_batches import batches
from .cascade_browser import browser_path
from .corpus import CACHE

PROPERTIES = """display position box-sizing width min-width max-width height min-height max-height
grid-template-columns grid-template-rows grid-template-areas grid-auto-columns grid-auto-rows
grid-auto-flow column-gap row-gap grid-column-start grid-column-end grid-row-start grid-row-end
fit-tolerance grid-lanes-direction grid-lanes-pack contain-intrinsic-width contain-intrinsic-height container-type
justify-content align-content justify-items align-items align-self justify-self order
flex-direction flex-wrap flex-basis flex-grow flex-shrink
direction writing-mode overflow-x overflow-y font-size font-family line-height white-space word-break
float clear aspect-ratio zoom transform text-orientation column-count column-width
-webkit-line-clamp line-clamp vertical-align baseline-source color background-color background-image
opacity visibility z-index box-shadow outline-style border-radius clip-path
text-align text-indent letter-spacing word-spacing text-shadow text-decoration-line font-weight
font-style filter mix-blend-mode mask-image background-clip content-visibility
rotate translate scale animation-name transition-duration contain content object-fit object-position""".split()
for side in ("left", "right", "top", "bottom"):
    PROPERTIES.extend((side, "margin-" + side, "padding-" + side, f"border-{side}-width"))
    PROPERTIES.extend((f"border-{side}-style", f"border-{side}-color"))

# The ancestor is display:none for every style read. Assert that percentages,
# fractions and auto are NOT resolved to used pixels by this browser.
SCRIPT = """
const frame = document.createElement('iframe');
frame.width = 800; frame.height = 600;
document.body.replaceChildren(frame);
const page = frame.contentDocument;
page.open();
page.write('<!doctype html><meta charset="utf-8"><body>');
page.close();
const doc = page.documentElement, body = page.body;
const computed = frame.contentWindow.getComputedStyle.bind(frame.contentWindow);
doc.style.setProperty('display', 'none', 'important');
const test = page.createElement('div');
test.style.cssText = 'display:grid; grid-template-columns:1fr 25%; height:50%';
body.replaceChildren(test);
const cs = computed(test);
if (cs.width !== 'auto' || cs.height !== '50%' || cs.gridTemplateColumns !== '1fr 25%')
  throw Error('CSSOM exposed used geometry');
test.style.cssText = 'width:100vw;height:100vh';
if (page.compatMode !== 'CSS1Compat' || cs.width !== '800px' || cs.height !== '600px')
  throw Error('unexpected CSS viewport or document mode');
test.style.cssText = 'min-width:0;min-height:auto';
if (!test.computedStyleMap || String(test.computedStyleMap().get('min-width')) !== '0px' ||
    String(test.computedStyleMap().get('min-height')) !== 'auto')
  throw Error('CSSOM does not distinguish auto and explicit zero minima');
function style(node) {
  const s = computed(node);
  // getComputedStyle resolves an auto minimum to 0px outside layout.
  // Typed OM preserves the computed keyword, even when set by var() or a logical minimum.
  const typed = node.computedStyleMap();
  // A hidden box has no used matrix. Preserve the computed transform
  // rather than silently treating a translated reference as untransformed.
  return fields.map(key => (key === 'min-width' || key === 'min-height' || key === 'transform')
                         ? String(typed.get(key)) : s.getPropertyValue(key));
}
test.style.cssText = '';
const defaults = style(test);
const documentDefaults = [style(doc), style(body)];
function wrapper(node, baseline) {
  const diff = {};
  style(node).forEach((value, i) => {
    if (value !== baseline[i]) diff[fields[i]] = value;
  });
  for (const pseudo of ['::before', '::after']) {
    const content = computed(node, pseudo).content;
    if (!['none', 'normal', ''].includes(content)) diff[pseudo] = content;
  }
  return diff;
}
const rules = page.createElement('style');
page.head.append(rules);
// Mirror authored tracks: CSSOM can drop the last named line inside auto-repeat.
const axes = ['grid-template-columns', 'grid-template-rows'];
function mirror(s) {
  for (const axis of [...axes, 'width']) {
    const value = s.getPropertyValue(axis);
    if (value) s.setProperty('--native-' + axis, value, s.getPropertyPriority(axis));
  }
}
const results = [];
const sources = ['auto', 'first', 'last'].every(s => CSS.supports('baseline-source', s));
for (const {css, nodes, selector, check_wrapper, lanes, outlines} of fixtures) {
  if (lanes && !(CSS.supports('display', 'grid-lanes') &&
                 CSS.supports('grid-lanes-direction', 'row track-reverse') &&
                 CSS.supports('grid-lanes-pack', 'dense') &&
                 CSS.supports('fit-tolerance', '0px') &&
                 CSS.supports('grid-template-columns', 'repeat(auto-fill, max-content)'))) {
    results.push(null);
    continue;
  }
  body.replaceChildren();
  rules.textContent = '* {--native-width:initial;--native-grid-template-columns:initial;--native-grid-template-rows:initial}' + css;
  for (const rule of rules.sheet.cssRules) if (rule.style) mirror(rule.style);
  const elements = [];
  for (const n of nodes) {
    const node = n.empty_svg ? page.createElementNS(n.empty_svg, 'svg') : page.createElement(n.tag);
    for (const [name, value] of Object.entries(n.attrs)) node.setAttribute(name, value);
    for (const [property, value] of (n.style_changes || [])) node.style.setProperty(property, value);
    mirror(node.style);
    (elements[n.parent] || body).append(node);
    if (n.text) node.textContent = n.text;
    elements.push(node);
  }
  const selected = new Set(page.querySelectorAll(selector));
  // CSSOM converts ch to the browser's own zero advance. Preserve
  // authored monospace multiples for a native shared-lane paint tree.
  const authored = lanes && check_wrapper && selector === '*' ?
    [css, ...nodes.map(n => n.attrs.style || '')].join(';') : '';
  const laneCh = /[0-9]ch/i.test(authored) && !/--native-|inline-size|\\bfont-stretch\\b/i.test(authored) &&
    elements.some((el, i) => nodes[i].parent === -1 &&
      ['inline-grid-lanes', 'inline-grid'].includes(computed(el).display) &&
      computed(el).fontFamily === 'monospace' && Array.from(el.querySelectorAll('*')).some(c =>
        axes.some(a => computed(c).getPropertyValue(a).startsWith('subgrid'))));
  results.push(elements.map((node, index) => {
    const diff = {};
    if (check_wrapper && !index)
      diff.wrapper = [wrapper(doc, documentDefaults[0]), wrapper(body, documentDefaults[1])];
    style(node).forEach((value, i) => {
      if (value !== defaults[i]) diff[fields[i]] = value;
    });
    if (!sources && /baseline-source/i.test(css + ';' + (nodes[index].attrs.style || '')))
      diff['unsupported-baseline-source'] = true;
    if (outlines && diff['outline-style'])
      for (const key of ['outline-color', 'outline-offset', 'outline-width'])
        diff[key] = computed(node).getPropertyValue(key);
    if (laneCh && diff['font-family'] === 'monospace' && nodes[index].parent !== -1) {
      const s = computed(node);
      const width = s.getPropertyValue('--native-width').trim();
      if (diff.width?.endsWith('px') && /^[0-9]+(?:\\.[0-9]+)?ch$/.test(width))
        diff['native-width-ch'] = parseFloat(width);
      const tracks = s.getPropertyValue('--native-grid-template-columns').trim();
      if (diff['grid-template-rows']?.startsWith('subgrid') &&
          /^(?:[0-9]+(?:\\.[0-9]+)?ch\\s*)+$/.test(tracks)) {
        diff['grid-template-columns'] = tracks;
        diff['native-columns-ch'] = true;
      }
    }
    for (const axis of axes) {
      if (!(diff[axis] || '').includes('repeat(auto-')) continue;
      const authored = computed(node).getPropertyValue('--native-' + axis);
      if (authored.split('[').length > diff[axis].split('[').length)
        diff[axis] = authored;
    }
    for (const pseudo of ['::before', '::after']) {
      const s = computed(node, pseudo);
      if (!['none', 'normal', ''].includes(s.content))
        diff[pseudo] = {content: s.content, display: s.display,
                       width: s.width, height: s.height, align: s.verticalAlign};
    }
    if (check_wrapper && !lanes && selector === '*' && css.includes('::first-line')) {
      const h = computed(node, '::first-line').lineHeight;
      if (h !== computed(node).lineHeight) diff['native-first-line'] = h;
      if (Array.from(rules.sheet.cssRules).some(r => r.selectorText?.includes('::first-line') &&
          (r.style.length !== 1 || !r.style.lineHeight))) diff['unsupported-first-line'] = true;
    }
    if (selected.has(node)) diff.selected = true;
    return diff;
  }));
}
rules.remove();
document.body.textContent = JSON.stringify([defaults[fields.indexOf('font-family')], results]);
"""


def page(fixtures):
    # Never interpolate raw WPT markup, script, image data or event handlers.
    clean = []
    for fixture in fixtures:
        nodes = [{k: v for k, v in node.items()
                  if k not in ("image", "offset_assertions", "column_assertion")}
                 for node in fixture.get("nodes", [])]
        clean.append({k: v for k, v in fixture.items() if k != "images"} | {"nodes": nodes})
    data = json.dumps(clean, ensure_ascii=True).replace("<", "\\u003c")
    return ('<!doctype html><meta charset="utf-8"><meta http-equiv="Content-Security-Policy" '
            'content="default-src \'none\';style-src \'unsafe-inline\';script-src \'nonce-cgpui\'">'
            '<body><script nonce="cgpui">const fixtures=' + data +
            ',fields=' + json.dumps(PROPERTIES) + ';\n' + SCRIPT + '</script>')


def computed_styles(fixtures, browser):
    # Preserve the original invocation's Blink feature set across chunks.
    lanes = bool(fixtures and fixtures[0].get("lanes"))
    results = []
    for batch in batches(fixtures):
        results.extend(_computed_batch(batch, browser, lanes))
    return results


def _computed_batch(fixtures, browser, lanes):
    CACHE.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=CACHE, prefix="cascade-") as tmp:
        folder = Path(tmp)
        source = folder / "cascade.html"
        source.write_text(page(fixtures), encoding="utf-8")
        flags = ["--enable-blink-features=CSSGridLanesLayout"] if lanes else []
        proc = subprocess.run([str(browser.resolve()), "--headless", "--no-first-run", *flags,
                               "--disable-extensions", "--disable-background-networking",
                               f"--user-data-dir={folder / 'profile'}", "--dump-dom", source.as_uri()],
                              capture_output=True, check=True, timeout=120)
        body = re.search(rb"<body>(.*?)</body>", proc.stdout, re.S)
        if not body or not body[1].startswith(b"["):
            raise ValueError("CSS cascade failed or browser exposed used layout")
        return cascade_fonts.attach(fixtures, json.loads(html.unescape(body[1].decode())))
