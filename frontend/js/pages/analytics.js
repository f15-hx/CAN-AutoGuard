import {renderStatCard} from "../components/StatCard.js";
import {renderLineChart,renderBarChart} from "../components/Charts.js";

export function renderAnalytics(){
  const stats=[
    {title:"Frames Analyzed",value:"12,480",subtitle:"Demo data",icon:"◈"},
    {title:"Detection Rate",value:"96.8%",subtitle:"Demo metric",icon:"◎"},
    {title:"Suspicious Frames",value:"24",subtitle:"Demo data",icon:"⚠"},
    {title:"Average Frame Rate",value:"52/s",subtitle:"Demo metric",icon:"↗"}
  ];

  return `
    <div class="overview-page">
      <div class="overview-welcome">
        <div>
          <h2>Security Analytics</h2>
          <p>Network activity statistics and security insights.</p>
        </div>
        <span class="badge badge-info">Demo Analytics</span>
      </div>

      <div class="stats-grid">
        ${stats.map(stat=>renderStatCard(stat.title,stat.value,stat.subtitle,stat.icon)).join("")}
      </div>

      <div class="overview-grid">
        ${renderLineChart("analytics-traffic-chart","CAN Traffic Trend")}
        ${renderBarChart("analytics-alert-chart","Alert Distribution")}
      </div>

      <div class="panel">
        <div class="panel-header">
          <h3 class="card-title">Analytics Summary</h3>
        </div>
        <div class="panel-body">
          <div class="empty-state">
            Analytics are currently displaying sample data.
            Real statistics will be available after backend integration.
          </div>
        </div>
      </div>
    </div>
  `;
}

export function initAnalyticsCharts(){
  const traffic=document.getElementById("analytics-traffic-chart");
  const alerts=document.getElementById("analytics-alert-chart");

  if(!window.Chart)return;

  if(traffic){
    new window.Chart(traffic,{
      type:"line",
      data:{
        labels:["10:00","10:05","10:10","10:15","10:20","10:25"],
        datasets:[{
          label:"Frames per second",
          data:[35,48,42,60,52,68],
          borderColor:"#38d996",
          backgroundColor:"rgba(56,217,150,0.12)",
          fill:true,
          tension:0.3
        }]
      },
      options:{
        responsive:true,
        maintainAspectRatio:false,
        plugins:{legend:{display:true}},
        scales:{
          y:{beginAtZero:true},
          x:{grid:{display:false}}
        }
      }
    });
  }

  if(alerts){
    new window.Chart(alerts,{
      type:"bar",
      data:{
        labels:["Low","Medium","High","Critical"],
        datasets:[{
          label:"Alerts",
          data:[12,7,4,1],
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
}
