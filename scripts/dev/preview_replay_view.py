"""Static offline view of this attempt only. No scripts, network or parent-supplied markup."""
from html import escape


def _row(step):
    tree = step.get('tree', {})
    comparison = step.get('comparison')
    detail = step.get('direction', step.get('resource', ''))
    if 'event' in step:
        detail += f" · 已消费 #{step['event']['sequence']}"
    if 'expected_percent' in step:
        detail += f" · 预期 {step['expected_percent']}%"
    if 'diagnostic' in step:
        pos = step['diagnostic']
        detail += f" · 拒绝于 {pos['line']}:{pos['column']}"
    if comparison:
        detail = f"{comparison['mismatched']} / {comparison['checked']} 不符"
    elif step['verb'] == 'wait':
        detail = f"≥ {step['minimum_frame']} · {step['percent']}%"
    frame = tree.get('frame', '')
    if 'frames' in step:
        frame = ' · '.join(f'{k.upper()} {v}' for k, v in step['frames'].items())
    fields = (step['id'], (step['window'] or '—').upper(), step['verb'], step['status'],
              frame, step.get('revision', tree.get('revision', '')),
              f"{tree['percent']}%" if tree else '', ('●' if tree['focused'] else '○') if tree else '', detail)
    return '<tr>' + ''.join(f'<td>{escape(str(value))}</td>' for value in fields) + '</tr>'


def write_view(output, report):
    recipe, parent = report['recipe'], report['retry_of']
    title = '控件换型与滑块恢复' if recipe['scene'] == 'progress-retire-slider-v1' else '双窗进度条'
    if report['output'] == 'state-only':
        title = '双窗热更新拒绝与恢复'
        expected = f"仅检查状态 · 拒绝后预期步长 {recipe['expected_step']}"
    else:
        expected = f"重载后预期 #{recipe['expected_fill']}"
    outcome = report['outcome']
    last = report['steps'][-1]
    parts = ["""<!doctype html><html lang="zh-CN"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<meta http-equiv="Content-Security-Policy" content="default-src 'none'; style-src 'unsafe-inline'; img-src 'self'">
<title>CGPUI · Progress</title><style>
body{margin:4vh auto;padding:0 4vw;max-width:1080px;background:#101623;color:#ebf0ff;font:16px/1.6 system-ui}
h1{font-size:26px}p,th,small{color:#adbbd2}section{overflow:auto}small{overflow-wrap:anywhere}
table{width:100%;border-collapse:collapse;text-align:left;white-space:nowrap}
td,th{border-bottom:1px solid #2a354b;padding:7px}td{font:14px/1.6 monospace}
figure{margin:0}img{width:100%;image-rendering:pixelated}a,.passed{color:#66d9c4}
.failed{color:#ff9b9b}.unverified{color:#ffda85}.images{display:grid;gap:20px;grid-template-columns:repeat(3,1fr)}
@media(max-width:680px){.images{grid-template-columns:1fr}}
</style><body><small>CGPUI   /   PROGRESS   ·   T2   /   TestContext   ·   非物理输入与出光验证</small>""",
             f"<h1>{title} · <span class='{outcome}'>{outcome}</span> {escape(report['failure'] or '')}</h1>",
             f"<p>{escape(recipe['system'])} / {escape(recipe['backend'])} · {escape(expected)}"
             f" · {'进程正常退出' if report['clean_exit'] else '退出未确认'}</p>"]
    if parent:
        same = '相同构建' if parent['same_build'] else '构建已变化'
        parts.append(f"<p>首跑失败：{escape(parent['run_id'])} · {escape(parent['failure'])} · {same} · 本页仅显示重试</p>")
    if report['failure'] == 'pixel-mismatch':
        sample = last['comparison']
        parts.append('<div class="images">')
        for key, label in [('expected', '预期'), ('actual', '实测'), ('diff', '差异')]:
            parts.append(f'<figure><img src="{key}.png" alt="{label}"><figcaption>{label}</figcaption></figure>')
        parts.append(f"</div><p>此帧预期 #{sample['fill']} · {sample['encoding']} RGBA8 · {sample['region']}"
                     f" · 每通道容差 {sample['tolerance']}"
                     f" · 洋红不符，黑色相符，灰色为排除的交界处（{sample['ignored']} 像素）</p>")
    parts.append('<section><table><thead><tr>' + ''.join(
        f'<th>{s}</th>' for s in ('#', '窗口', '步骤', '协议回执', '帧', '资源版', '值', '焦点', '动作 / 断言'))
                 + '</tr></thead><tbody>')
    parts.extend(map(_row, report['steps']))
    parts.append('</tbody></table></section><p>协议成功不代表断言成功。● 滑块有焦点，○ 未聚焦。</p>'
                 f'<small>{escape(output.name)} · <a href="report.json">脱敏记录</a></small></body></html>')
    with (output / 'index.html').open('x', encoding='utf-8') as stream:
        stream.write('\n'.join(parts))
