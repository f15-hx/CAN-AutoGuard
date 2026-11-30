import {renderStatCard} from "../components/StatCard.js";
import {renderAlertTable} from "../components/AlertTable.js";
import {renderBarChart} from "../components/Charts.js";

export function renderAlerts(){
  const stats=[
    {title:"Total Alerts",value:"24",subtitle:"Sample events",icon:"⚠"},
    {title:"Critical Alerts",value:"1",subtitle:"Critical severity",icon:"●"},
    {title:"High Alerts",value:"4",subtitle:"High severity",icon:"▲"},
    {title:"Resolved Alerts",value:"19",subtitle:"Sample resolved events",icon:"✓"}
  ];

  const alerts=[
    {time:"10:25:14",severity:"Critical",ecu:"ECU-03",type:"Rate Anomaly",description:"Abnormal message frequency detected"},
    {time:"10:22:08",severity:"High",ecu:"ECU-02",type:"Unknown CAN ID",description:"Unrecognized CAN identifier observed"},
    {time:"10:18:45",severity:"High",ecu:"ECU-04",type:"Replay Detection",description:"Repeated message pattern detected"},
    {time:"10:15:32",severity:"Medium",ecu:"ECU-01",type:"Traffic Warning",description:"Traffic rate exceeded expected range"},
    {time:"10:10:21",severity:"Low",ecu:"ECU-02",type:"Monitor Event",description:"Monitoring event recorded"}
  ];

  return `
    <div class="overview-page">
      <div class="overview-welcome">
        <div>
          <h2>Security Alerts</h2>
          <p>Review detected events and network security warnings.</p>
        </div>
        <span class="badge badge-warning">Demo Alerts</span>
      </div>

      <div class="stats-grid">
        ${stats.map(stat=>renderStatCard(stat.title,stat.value,stat.subtitle,stat.icon)).join("")}
      </div>

      <div class="overview-grid">
        ${renderBarChart("alerts-severity-chart","Alerts by Severity")}
        <div class="panel">
          <div class="panel-header">
            <h3 class="card-title">Alert Status</h3>
          </div>
          <div class="panel-body">
            <div class="empty-state">
              19 sample alerts resolved.<br>
              5 sample alerts require review.
            </div>
          </div>
        </div>
      </div>

      <div class="panel overview-alerts">
        <div class="panel-header">
          <h3 class="card-title">Recent Security Events</h3>
        </div>
        <div class="panel-body">
          ${renderAlertTable(alerts)}
        </div>
      </div>
    </div>
  `;
}

export function initAlertsCharts(){
  const canvas=document.getElementById("alerts-severity-chart");
  if(!canvas||!window.Chart)return;

  new window.Chart(canvas,{
    type:"bar",
    data:{
      labels:["Low","Medium","High","Critical"],
      datasets:[{
        label:"Alert Count",
        data:[8,11,4,1],
        backgroundColor:["#38d996","#f5c542","#f08c46","#ef5350"]
      }]
    },
    options:{
      responsive:true,
      maintainAspectRatio:false,
      plugins:{legend:{display:false}},
      scales:{
        y:{beginAtZero:true},
        x:{grid:{display:false}}
      }
    }
  });
}
