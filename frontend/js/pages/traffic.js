// Owner: M1 | Live traffic page
// Polls GET /api/frames once per second and shows the newest frames. Suspicious frames are red.
import {get} from "../api.js";
import {renderFilterBar,bindFilterBar,setFilterStatus} from "../components/FilterBar.js";
import {renderFrameTable} from "../components/FrameTable.js";
import {renderFrameDetail} from "../components/FrameDetailPanel.js";
import {renderStatCard} from "../components/StatCard.js";

let timer;
const state={id:"",flaggedOnly:false,paused:false,minSeq:0,lastSeq:0,selected:null,frames:[]};

export function renderTraffic(){
  return `
    <div class="traffic-page">
      <div class="stats-grid">
        ${renderStatCard("Frames shown",'<span id="tf-shown">0</span>',"Newest frames in the buffer","◈")}
        ${renderStatCard("Suspicious",'<span id="tf-bad">0</span>',"Flagged among the frames shown","⚠")}
      </div>
      <div class="panel">
        <div class="panel-header"><h3 class="card-title">Live CAN traffic</h3></div>
        <div class="panel-body">
          ${renderFilterBar(state)}
          <div id="tf-table"></div>
        </div>
      </div>
      <div class="panel" id="tf-detail">${renderFrameDetail(null)}</div>
    </div>`;
}

function query(){
  const params=["limit=200"];
  if(/^(0x[0-9a-f]+|\d+)$/i.test(state.id))params.push("id="+encodeURIComponent(state.id));
  if(state.flaggedOnly)params.push("flagged=true");
  return "/frames?"+params.join("&");
}

function draw(){
  const table=document.getElementById("tf-table");
  if(!table)return;
  const frames=state.frames.filter(f=>f.seq>state.minSeq);
  table.innerHTML=renderFrameTable(frames,state.selected);
  const shown=document.getElementById("tf-shown");
  const bad=document.getElementById("tf-bad");
  if(shown)shown.textContent=Math.min(frames.length,200);
  if(bad)bad.textContent=frames.slice(0,200).filter(f=>f.flagged).length;
}

async function refresh(){
  try{
    const data=await get(query());
    state.frames=data.items||[];
    if(state.frames.length)state.lastSeq=Math.max(state.lastSeq,state.frames[0].seq);
    draw();
    setFilterStatus(state.paused?"Paused":"Live · "+new Date().toLocaleTimeString());
  }catch{
    setFilterStatus("Offline: is the backend running?");
  }
}

async function select(seq){
  state.selected=seq;
  draw();
  const panel=document.getElementById("tf-detail");
  if(!panel)return;
  try{
    panel.innerHTML=renderFrameDetail(await get("/frames/"+seq));
  }catch{
    panel.innerHTML=renderFrameDetail(null,"This frame is no longer in the buffer.");
  }
}

export function initTraffic(){
  clearInterval(timer);
  const table=document.getElementById("tf-table");
  if(!table)return;
  bindFilterBar(state,()=>{
    if(state.paused){draw();return;}
    refresh();
  });
  table.addEventListener("click",event=>{
    const row=event.target.closest("tr[data-seq]");
    if(row)select(Number(row.dataset.seq));
  });
  timer=setInterval(()=>{
    if(!table.isConnected){clearInterval(timer);return;}
    if(!state.paused)refresh();
  },1000);
  refresh();
}
