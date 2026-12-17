import {renderStatCard} from "../components/StatCard.js";
import {renderEcuHealthGrid} from "../components/EcuHealthGrid.js";
import {renderAlertTable} from "../components/AlertTable.js";
import {renderLineChart} from "../components/Charts.js";
import {get} from "../api.js";

let timer;
const safe=s=>String(s).replace(/&/g,"&amp;").replace(/</g,"&lt;");

export function renderOverview(){
  const stats=[
    ["Total Frames","live-frames","CAN frames received","◈"],
    ["Security Alerts","live-alerts","Alerts detected","⚠"],
    ["Active ECUs","live-ecus","Currently sending","⌘"],
    ["System Status","live-status","Backend connection","●"]
  ];
  return `
    <div class="overview-page">
      <div class="overview-welcome">
        <div><h2>Security Overview</h2><p>Monitor vehicle network activity and security health.</p></div>
        <span class="badge badge-info">Simulation Dashboard</span>
      </div>
      <div class="stats-grid">
        ${stats.map(([t,id,sub,icon])=>renderStatCard(t,`<span id="${id}">0</span>`,sub,icon)).join("")}
      </div>
      <div class="overview-grid">
        ${renderLineChart("traffic-chart","CAN Traffic Overview")}
        <div class="panel">
          <div class="panel-header"><h3 class="card-title">ECU Health</h3></div>
          <div class="panel-body" id="live-ecu-grid">${renderEcuHealthGrid([])}</div>
        </div>
      </div>
      <div class="panel overview-alerts">
        <div class="panel-header"><h3 class="card-title">Recent Security Alerts</h3></div>
        <div class="panel-body" id="live-alert-table">${renderAlertTable([])}</div>
      </div>
    </div>
  `;
}

export function initOverviewCharts(){
  clearInterval(timer);
  const canvas=document.getElementById("traffic-chart");
  if(!canvas)return;
  const chart=window.Chart?new window.Chart(canvas,{
    type:"line",
    data:{labels:[],datasets:[{label:"Frames per second",data:[],borderColor:"#38d996",tension:0.3}]},
    options:{responsive:true,maintainAspectRatio:false,animation:false,scales:{y:{beginAtZero:true}}}
  }):null;
  const set=(id,value)=>{
    const el=document.getElementById(id);
    if(el)el.textContent=value;
  };

  async function refresh(){
    try{
      const [s,e,a,t]=await Promise.all([
        get("/stats"),get("/ecus"),get("/alerts?limit=5"),get("/stats/timeseries?windowSec=60")
      ]);
      if(!canvas.isConnected)return;
      set("live-frames",s.framesTotal);
      set("live-alerts",s.alertsTotal);
      set("live-ecus",e.items.filter(x=>x.status!=="offline").length);
      set("live-status","Live");
      document.getElementById("live-ecu-grid").innerHTML=renderEcuHealthGrid(e.items.map(x=>({
        name:x.name,status:x.status,rate:x.framesPerSec,
        lastSeen:x.lastSeenUs===null?null:`${(x.lastSeenUs/1e6).toFixed(1)} s`
      })));
      document.getElementById("live-alert-table").innerHTML=renderAlertTable(a.items.map(x=>({
        time:`${(x.timestampUs/1e6).toFixed(2)} s`,severity:x.severity,ecu:x.idHex,
        type:x.category,description:safe(x.message)
      })));
      if(chart){
        const points=t.points.slice(0,-1);   // last second is still filling
        chart.data.labels=points.map(p=>`${p.tUs/1e6}s`);
        chart.data.datasets[0].data=points.map(p=>p.frames);
        chart.update();
      }
    }catch{
      if(canvas.isConnected)set("live-status","Offline");
    }
    if(canvas.isConnected)timer=setTimeout(refresh,1000);
  }
  refresh();
}