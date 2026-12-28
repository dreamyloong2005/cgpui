"""An offline player for captured PNGs. JavaScript only chooses recorded frames."""
PAGE = """<!doctype html><html lang="zh"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>CGPUI · Flex 动画复核</title>
<style>
body{font:16px/1.5 system-ui;margin:2em auto;max-width:950px;color:#162538;background:#eef3f7;padding:0 12px}
section{background:white;padding:18px 24px;margin:18px 0;border-radius:12px}
h2{font-size:18px;overflow-wrap:anywhere}a{color:#165876}small{color:#485a70}
input{display:block;width:100%;accent-color:#166b67;margin:16px 0}button{font:inherit;color:#12544e;
background:#edf6f6;border:1px solid #9cc8c3;border-radius:5px;padding:5px 14px;margin:3px 6px 3px 0}
img{display:block}output{font:14px/1.6 monospace;display:block;margin-top:12px;overflow-wrap:anywhere}
.panel{display:block;position:relative;width:max-content}.hit{position:absolute}
div{overflow-x:auto}iframe{border:0;display:block}p{max-width:85ch}
</style><h1>CGPUI · Flex 动画复核</h1>
<p>8 项均待人工判定。将指针移入图中的 Flex 容器开始回放，移出还原。也可以用按钮和方向键逐帧查看。</p>
<p>回放仅展示 CGPUI 采样时的绘制结果。过渡使用 CSS 默认 ease 曲线，每 50ms 采样，
另查 1ms 和 1001ms。高度动画每 10ms 采样，循环播放一个往返周期。
静态对照单独由浏览器排版，字体和字宽可能与原生图像不同。</p>"""

SCRIPT = """
<script>
const packet=JSON.parse(document.getElementById("capture").textContent);
document.querySelectorAll("section").forEach((el,index)=>{
 const {frames,loop}=packet.cases[index], last=frames.length-1, begin=loop?0:1, end=loop?last:last-1;
 const at=q=>el.querySelector(q), image=at("img"), progress=at("input"), caption=at("output");
 const hit=at(".hit");
 const [play,pause,prev,next,reset]=el.querySelectorAll("button");
 let cursor=0, active=0, hover=false;
 function show(i){
   cursor=Math.max(0,Math.min(last,i));
   const f=frames[cursor];
   progress.value=cursor;
   image.src="data:image/png;base64,"+packet.images[f.png];
   const [left,top,width,height]=f.hit;
   Object.assign(hit.style,{left:left+"px",top:top+"px",width:width+"px",height:height+"px"});
   const mark=f.time<0?"悬停前":f.sample==="leave"?"移出":f.time+" ms";
   caption.textContent=mark+"  ·  "+f.sample+"  ·  x, y, w, h: "+f.bounds.map(v=>+v.toFixed(3)).join(", ");
 }
 function stop(){cancelAnimationFrame(active);active=0}
 function start(){
   stop();show(begin);
   const epoch=performance.now(), length=frames[end].time;
   function tick(now){
     const elapsed=Math.max(0,now-epoch);
     const t=loop ? elapsed%length : Math.min(elapsed,length);
     let i=begin;
     while(i<end && frames[i+1].time<=t) ++i;
     if(i!==cursor) show(i);
     active=!loop && t===length ? 0 : requestAnimationFrame(tick);
   }
   active=requestAnimationFrame(tick);
 }
 function seek(i){hover=false;stop();show(i)}
 progress.max=last;
 progress.oninput=()=>seek(Number(progress.value));
 play.onclick=start; pause.onclick=()=>seek(cursor);
 prev.onclick=()=>seek(cursor-1); next.onclick=()=>seek(cursor+1); reset.onclick=()=>seek(0);
 if(!loop){
   hit.onpointerenter=()=>{hover=true;start()};
   hit.onpointerleave=()=>{if(hover) seek(last)};
 }
 show(0);
 if(loop && !matchMedia("(prefers-reduced-motion: reduce)").matches) start();
});
</script></html>"""
