"""Offline worksheet. Never infer human decisions from native measurements."""
from html import escape
import json


def html(sheet):
    blocks = []
    for i, item in enumerate(sheet["decisions"], 1):
        link = escape(item["href"], quote=True)
        blocks.append(f"""<section><a href="{link}" target="_blank" rel="noopener">{i:02} · {escape(item["file"])}</a>
<select aria-label="结论 {i}"><option value="">待复核</option><option value="passed">通过</option>
<option value="failed">失败</option></select>
<input aria-label="观察 {i}" placeholder="逐项填写实际观察或失败原因"></section>""")
    payload = json.dumps(sheet, ensure_ascii=False).replace("<", "\\u003c")
    return HEAD + "".join(blocks) + f'<script id="sheet" type="application/json">{payload}</script>' + EXPORT


HEAD = """<!doctype html><html lang="zh"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>CGPUI · Flex 人工复核</title><style>
body{font:16px/1.6 system-ui;margin:auto;padding:0 16px;max-width:1080px;color:#182933;background:#f1f5f9}
header{position:sticky;top:0;background:#f1f5f9;padding:14px 0}section{display:grid;gap:10px;background:white;
padding:14px;margin-bottom:8px;grid-template-columns:1fr auto minmax(180px,35%);align-items:center}
a{color:#105b79;overflow-wrap:anywhere}input,button,select{font:inherit;padding:4px;min-width:0}
button{background:#12544e;color:white;border:none;padding:6px 14px}
@media(max-width:760px){section{grid-template-columns:1fr}header{position:static}}</style>
<h1>CGPUI · Flex 人工复核</h1>
<p>点击每一项查看原始说明与原生绘制。请检查全部面板、动画过程和每张打印页，再填写结论与观察。
无法判断请保留“待复核”。此表不自动保存，离开前请导出。证据仅适用于生成时的版本和平台。</p>
<p><a href="visual.html">视觉 16 项</a>　<a href="manual.html">交互 8 项</a>　<a href="pages.html">分页 13 项</a></p>
<header><label>复核者 <input id="reviewer" required></label>
<button type="button" id="save">导出复核记录</button> <output></output></header>"""

EXPORT = """<script>
const sheet=JSON.parse(document.getElementById('sheet').textContent);
const rows=Array.from(document.querySelectorAll('section'));
function update(){
 sheet.reviewer=document.getElementById('reviewer').value.trim();
 rows.forEach((row,i)=>{
   const entry=sheet.decisions[i];
   entry.verdict=row.querySelector('select').value||null;
   const note=row.querySelector('input'); note.required=!!entry.verdict;
   entry.note=note.value.trim();
   note.setCustomValidity(entry.verdict&&!entry.note?'请填写此项观察':'');
 });
 document.querySelector('output').textContent=sheet.decisions.filter(x=>x.verdict).length+' / '+rows.length;
}
document.addEventListener('input',update);update();
document.getElementById('save').onclick=()=>{
 update();
 for(const input of document.querySelectorAll('input')) if(!input.reportValidity()) return;
 const link=document.createElement('a');link.download='flex-verdicts.json';
 link.href=URL.createObjectURL(new Blob([JSON.stringify(sheet,null,2)],{type:'application/json'}));
 link.click();setTimeout(()=>URL.revokeObjectURL(link.href),5000);
};
</script></html>"""
