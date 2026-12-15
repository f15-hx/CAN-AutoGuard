// Owner: M4
import {renderStatCard} from "../components/StatCard.js";
import {renderStatusBadge} from "../components/StatusBadge.js";
import {renderBarChart} from "../components/Charts.js";
import {get} from "../api.js";

const levels=["low","medium","high","critical"];
const cap=s=>s.charAt(0).toUpperCase()+s.slice(1);
const safe=s=>String(s).replace(/&/g,"&amp;").replace(/</g,"&lt;");
let alertData=[];
let timer;

export function renderAlerts(){
  return `
    <div class="overview-page">
      <div class="overview-welcome">
        <div><h2>Security Alerts</h2><p>Live alerts from the detection engine.</p></div>
        <span class="badge badge-info" id="alerts-state">Connecting</span>
      </div>
      <div class="stats-grid" id="alerts-stats"></div>
      ${renderBarChart("alerts-severity-chart","Alerts by Severity")}
      <div class="panel overview-alerts">
        <div class="panel-header"><h3 class="card-title">Latest 100 Alerts</h3></div>
        <div class="panel-body">
          <div class="traffic-filters">
            <input id="alert-search" type="text" placeholder="Search message or CAN ID...">
            <select id="severity-filter">
              <option value="all">All Severities</option>
              ${levels.map(l=>`<option value="${l}">${cap(l)}</option>`).join("")}
            </select>
          </div>
          <div class="table-container">
            <table>
              <thead><tr><th>Log time</th><th>Severity</th><th>CAN ID</th><th>Type</th><th>Description</th><th>Count</th></tr></thead>
              <tbody id="alerts-table-body"></tbody>
            </table>
          </div>
        </div>
      </div>
    </div>
  `;
}

function renderRows(){
  const tbody=document.getElementById("alerts-table-body");
  if(!tbody)return;
  const search=document.getElementById("alert-search").value.toLowerCase();
  const severity=document.getElementById("severity-filter").value;
  const hex=id=>"0x"+id.toString(16).toUpperCase();
  const rows=alertData
    .filter(a=>severity==="all"||a.severity===severity)
    .filter(a=>(a.message+" "+hex(a.canId)).toLowerCase().includes(search))
    .sort((a,b)=>b.id-a.id)
    .slice(0,100);
  tbody.innerHTML=rows.length?rows.map(a=>`
    <tr>
      <td>${(a.timestampUs/1e6).toFixed(2)}s</td>
      <td>${renderStatusBadge(cap(a.severity))}</td>
      <td>${hex(a.canId)}</td>
      <td>${cap(a.category)}</td>
      <td>${safe(a.message)}</td>
      <td>${(a.details&&a.details.count)||1}</td>
    </tr>`).join(""):`<tr><td colspan="6" class="empty-state">No alerts to show.</td></tr>`;
}

export function initAlertsCharts(){
  clearTimeout(timer);
  const tbody=document.getElementById("alerts-table-body");
  const canvas=document.getElementById("alerts-severity-chart");
  const chart=canvas&&window.Chart?new window.Chart(canvas,{
    type:"bar",
    data:{labels:levels.map(cap),datasets:[{data:[0,0,0,0],backgroundColor:["#38d996","#f5c542","#f08c46","#ef5350"]}]},
    options:{responsive:true,maintainAspectRatio:false,plugins:{legend:{display:false}},scales:{y:{beginAtZero:true}}}
  }):null;

  document.getElementById("alert-search").addEventListener("input",renderRows);
  document.getElementById("severity-filter").addEventListener("change",renderRows);

  async function refresh(){
    try{
      const data=await get("/alerts");
      if(!tbody.isConnected)return;
      alertData=data.items;
      const counts=levels.map(l=>alertData.filter(a=>a.severity===l).length);
      document.getElementById("alerts-stats").innerHTML=
        renderStatCard("Total Alerts",String(data.total),"Stored alerts","⚠")+
        renderStatCard("Critical",String(counts[3]),"Critical severity","●")+
        renderStatCard("High",String(counts[2]),"High severity","▲")+
        renderStatCard("Medium / Low",String(counts[1]+counts[0]),"Lower severity","!");
      if(chart){chart.data.datasets[0].data=counts;chart.update();}
      document.getElementById("alerts-state").textContent="Live";
      renderRows();
    }catch{
      if(!tbody.isConnected)return;
      document.getElementById("alerts-state").textContent="Offline";
    }
    timer=setTimeout(refresh,3000);
  }
  refresh();
}