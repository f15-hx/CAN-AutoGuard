import {renderStatCard} from "../components/StatCard.js";
import {renderLineChart,renderBarChart} from "../components/Charts.js";
import {get} from "../api.js";

let timer;

export function renderAnalytics(){
  return `
    <div class="overview-page">
      <div class="overview-welcome">
        <div><h2>Security Analytics</h2><p>Last 60 seconds of bus activity.</p></div>
        <span class="badge badge-info" id="analytics-state">Connecting</span>
      </div>
      <div class="stats-grid" id="analytics-stats"></div>
      <div class="overview-grid">
        ${renderLineChart("analytics-traffic-chart","Bus Load (%)")}
        ${renderBarChart("analytics-alert-chart","Alerts by Severity")}
      </div>
      ${renderLineChart("analytics-rate-chart","New Alerts per Second")}
    </div>
  `;
}

export function initAnalyticsCharts(){
  clearTimeout(timer);
  const state=document.getElementById("analytics-state");
  const make=(id,type,color)=>window.Chart?new window.Chart(document.getElementById(id),{
    type,
    data:{labels:[],datasets:[{data:[],borderColor:color,backgroundColor:color}]},
    options:{responsive:true,maintainAspectRatio:false,animation:false,
      plugins:{legend:{display:false}},scales:{y:{beginAtZero:true}}}
  }):null;
  const load=make("analytics-traffic-chart","line","#38d996");
  const severity=make("analytics-alert-chart","bar","#f08c46");
  const rate=make("analytics-rate-chart","line","#ef5350");
  const fill=(chart,labels,data)=>{
    if(!chart)return;
    chart.data.labels=labels;
    chart.data.datasets[0].data=data;
    chart.update();
  };

  async function refresh(){
    try{
      const [s,t]=await Promise.all([get("/stats"),get("/stats/timeseries?windowSec=60")]);
      if(!state.isConnected)return;
      state.textContent="Live";
      document.getElementById("analytics-stats").innerHTML=
        renderStatCard("Frames Analyzed",s.framesTotal,"Since start","◈")+
        renderStatCard("Frame Rate",`${s.framesPerSec}/s`,"Last full second","↗")+
        renderStatCard("Bus Load",`${s.busLoadPct.toFixed(1)}%`,"Last full second","◎")+
        renderStatCard("Alerts",s.alertsTotal,"Since start","⚠");
      const points=t.points.slice(0,-1);
      const labels=points.map(p=>`${p.tUs/1e6}s`);
      fill(load,labels,points.map(p=>p.busLoadPct));
      fill(rate,labels,points.map(p=>p.alerts));
      const levels=["low","medium","high","critical"];
      fill(severity,levels,levels.map(l=>s.alertsBySeverity[l]));
    }catch{
      if(state.isConnected)state.textContent="Offline";
    }
    if(state.isConnected)timer=setTimeout(refresh,1000);
  }
  refresh();
}
