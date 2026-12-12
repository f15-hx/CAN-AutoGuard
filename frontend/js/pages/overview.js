import {renderStatCard} from "../components/StatCard.js";
import {renderEcuHealthGrid} from "../components/EcuHealthGrid.js";
import {renderAlertTable} from "../components/AlertTable.js";
import {renderLineChart} from "../components/Charts.js";
import {get} from "../api.js";

let timer;

export function renderOverview(){
  const stats=[
    {title:"Total Frames",value:'<span id="live-frames">0</span>',subtitle:"CAN frames received",icon:"◈"},
    {title:"Security Alerts",value:'<span id="live-alerts">0</span>',subtitle:"Alerts detected",icon:"⚠"},
    {title:"Active ECUs",value:"0",subtitle:"Connected ECUs",icon:"⌘"},
    {title:"System Status",value:'<span id="live-status">Ready</span>',subtitle:"Backend connection",icon:"●"}
  ];
  return `
    <div class="overview-page">
      <div class="overview-welcome">
        <div>
          <h2>Security Overview</h2>
          <p>Monitor vehicle network activity and security health.</p>
        </div>
        <span class="badge badge-info">Simulation Dashboard</span>
      </div>
      <div class="stats-grid">
        ${stats.map(s=>renderStatCard(s.title,s.value,s.subtitle,s.icon)).join("")}
      </div>
      <div class="overview-grid">
        ${renderLineChart("traffic-chart","CAN Traffic Overview")}
        <div class="panel">
          <div class="panel-header"><h3 class="card-title">ECU Health</h3></div>
          <div class="panel-body">${renderEcuHealthGrid([])}</div>
        </div>
      </div>
      <div class="panel overview-alerts">
        <div class="panel-header"><h3 class="card-title">Recent Security Alerts</h3></div>
        <div class="panel-body">${renderAlertTable([])}</div>
      </div>
    </div>
  `;
}

export function initOverviewCharts(){
  clearInterval(timer);
  const canvas=document.getElementById("traffic-chart");
  if(!canvas||!window.Chart)return;
  const chart=new window.Chart(canvas,{
    type:"line",
    data:{labels:[],datasets:[{label:"Frames per second",data:[],borderColor:"#38d996",tension:0.3}]},
    options:{responsive:true,maintainAspectRatio:false,scales:{y:{beginAtZero:true}}}
  });
  const set=(id,value)=>{
    const el=document.getElementById(id);
    if(el)el.textContent=value;
  };
  let previous=null;

  timer=setInterval(async()=>{
    if(!canvas.isConnected){clearInterval(timer);return;}
    try{
      const s=await get("/stats");
      if(!canvas.isConnected)return;
      set("live-frames",s.framesProcessed);
      set("live-alerts",s.alerts);
      set("live-status","Live");
      chart.data.labels.push(new Date().toLocaleTimeString());
      chart.data.datasets[0].data.push(previous===null?0:s.framesProcessed-previous);
      previous=s.framesProcessed;
      if(chart.data.labels.length>20){
        chart.data.labels.shift();
        chart.data.datasets[0].data.shift();
      }
      chart.update();
    }catch{
      set("live-status","Offline");
    }
  },1000);
}