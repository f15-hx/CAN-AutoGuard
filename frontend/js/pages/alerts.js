// Owner: M4
import {renderStatCard} from "../components/StatCard.js";
import {renderStatusBadge} from "../components/StatusBadge.js";
import {renderBarChart} from "../components/Charts.js";

let alertData=[
  {id:1,time:"10:25:14",severity:"Critical",ecu:"ECU-03",type:"Rate Anomaly",description:"Abnormal message frequency detected",status:"Active"},
  {id:2,time:"10:22:08",severity:"High",ecu:"ECU-02",type:"Unknown CAN ID",description:"Unrecognized CAN identifier observed",status:"Active"},
  {id:3,time:"10:18:45",severity:"High",ecu:"ECU-04",type:"Replay Detection",description:"Repeated message pattern detected",status:"Active"},
  {id:4,time:"10:15:32",severity:"Medium",ecu:"ECU-01",type:"Traffic Warning",description:"Traffic rate exceeded expected range",status:"Resolved"},
  {id:5,time:"10:10:21",severity:"Low",ecu:"ECU-02",type:"Monitor Event",description:"Monitoring event recorded",status:"Resolved"}
];

function renderStats(){
  const active=alertData.filter(alert=>alert.status==="Active").length;
  const critical=alertData.filter(alert=>alert.severity==="Critical").length;
  const high=alertData.filter(alert=>alert.severity==="High").length;

  const stats=[
    {title:"Total Alerts",value:String(alertData.length),subtitle:"Sample events",icon:"⚠"},
    {title:"Critical Alerts",value:String(critical),subtitle:"Critical severity",icon:"●"},
    {title:"High Alerts",value:String(high),subtitle:"High severity",icon:"▲"},
    {title:"Active Alerts",value:String(active),subtitle:"Require review",icon:"!"}
  ];

  const container=document.getElementById("alerts-stats");
  if(container){
    container.innerHTML=stats.map(stat=>renderStatCard(stat.title,stat.value,stat.subtitle,stat.icon)).join("");
  }

  const resolved=alertData.filter(alert=>alert.status==="Resolved").length;
  const status=document.getElementById("alert-status-summary");
  if(status){
    status.innerHTML=`
      <div class="empty-state">
        <strong>${active} active alerts</strong><br>
        ${resolved} resolved alerts
      </div>
    `;
  }

  updateSeverityChart();
}

function updateSeverityChart(){
  const canvas=document.getElementById("alerts-severity-chart");
  if(!canvas||!canvas.chart)return;

  canvas.chart.data.datasets[0].data=[
    alertData.filter(a=>a.severity==="Low").length,
    alertData.filter(a=>a.severity==="Medium").length,
    alertData.filter(a=>a.severity==="High").length,
    alertData.filter(a=>a.severity==="Critical").length
  ];
  canvas.chart.update();
}

function renderFilteredAlerts(){
  const search=document.getElementById("alert-search")?.value.toLowerCase()||"";
  const severity=document.getElementById("severity-filter")?.value||"all";
  const type=document.getElementById("type-filter")?.value||"all";
  const status=document.getElementById("status-filter")?.value||"all";

  const filtered=alertData.filter(alert=>{
    const matchesSearch=[alert.ecu,alert.type,alert.description].some(value=>value.toLowerCase().includes(search));
    const matchesSeverity=severity==="all"||alert.severity.toLowerCase()===severity;
    const matchesType=type==="all"||alert.type===type;
    const matchesStatus=status==="all"||alert.status.toLowerCase()===status;
    return matchesSearch&&matchesSeverity&&matchesType&&matchesStatus;
  });

  const tbody=document.getElementById("alerts-table-body");
  if(!tbody)return;

  if(!filtered.length){
    tbody.innerHTML=`<tr><td colspan="6" class="empty-state">No alerts match your filters.</td></tr>`;
    return;
  }

  tbody.innerHTML=filtered.map(alert=>`
    <tr>
      <td>${alert.time}</td>
      <td>${renderStatusBadge(alert.severity)}</td>
      <td>${alert.ecu}</td>
      <td>${alert.type}</td>
      <td>${alert.description}</td>
      <td>
        ${alert.status==="Active"
          ?`<button class="btn btn-primary resolve-alert" data-id="${alert.id}">Resolve</button>`
          :`<span class="badge badge-success">Resolved</span>`}
      </td>
    </tr>
  `).join("");
}

export function renderAlerts(){
  return `
    <div class="overview-page">
      <div class="overview-welcome">
        <div>
          <h2>Security Alerts</h2>
          <p>Review, filter, and manage detected security events.</p>
        </div>
        <span class="badge badge-warning">Demo Alerts</span>
      </div>

      <div class="stats-grid" id="alerts-stats"></div>

      <div class="overview-grid">
        ${renderBarChart("alerts-severity-chart","Alerts by Severity")}
        <div class="panel">
          <div class="panel-header">
            <h3 class="card-title">Alert Status</h3>
          </div>
          <div class="panel-body" id="alert-status-summary"></div>
        </div>
      </div>

      <div class="panel overview-alerts">
        <div class="panel-header">
          <h3 class="card-title">Recent Security Events</h3>
        </div>
        <div class="panel-body">
          <div class="traffic-filters">
            <input id="alert-search" type="text" placeholder="Search ECU, type, description...">
            <select id="severity-filter">
              <option value="all">All Severities</option>
              <option value="critical">Critical</option>
              <option value="high">High</option>
              <option value="medium">Medium</option>
              <option value="low">Low</option>
            </select>
            <select id="type-filter">
              <option value="all">All Types</option>
              <option value="Rate Anomaly">Rate Anomaly</option>
              <option value="Unknown CAN ID">Unknown CAN ID</option>
              <option value="Replay Detection">Replay Detection</option>
              <option value="Traffic Warning">Traffic Warning</option>
              <option value="Monitor Event">Monitor Event</option>
            </select>
            <select id="status-filter">
              <option value="all">All Statuses</option>
              <option value="active">Active</option>
              <option value="resolved">Resolved</option>
            </select>
            <button id="clear-alert-filters" class="btn">Clear Filters</button>
          </div>
          <div class="table-container">
            <table>
              <thead>
                <tr>
                  <th>Time</th>
                  <th>Severity</th>
                  <th>ECU</th>
                  <th>Alert Type</th>
                  <th>Description</th>
                  <th>Status / Action</th>
                </tr>
              </thead>
              <tbody id="alerts-table-body"></tbody>
            </table>
          </div>
        </div>
      </div>
    </div>
  `;
}

export function initAlertsCharts(){
  renderStats();
  renderFilteredAlerts();

  ["alert-search","severity-filter","type-filter","status-filter"].forEach(id=>{
    const control=document.getElementById(id);
    if(control){
      control.addEventListener("input",renderFilteredAlerts);
      control.addEventListener("change",renderFilteredAlerts);
    }
  });

  const clear=document.getElementById("clear-alert-filters");
  if(clear){
    clear.addEventListener("click",()=>{
      document.getElementById("alert-search").value="";
      document.getElementById("severity-filter").value="all";
      document.getElementById("type-filter").value="all";
      document.getElementById("status-filter").value="all";
      renderFilteredAlerts();
    });
  }

  const tbody=document.getElementById("alerts-table-body");
  if(tbody){
    tbody.addEventListener("click",event=>{
      const button=event.target.closest(".resolve-alert");
      if(!button)return;

      const id=Number(button.dataset.id);
      const alert=alertData.find(item=>item.id===id);
      if(alert&&alert.status==="Active"){
        alert.status="Resolved";
        renderFilteredAlerts();
        renderStats();
      }
    });
  }

  const canvas=document.getElementById("alerts-severity-chart");
  if(canvas&&window.Chart){
    if(canvas.chart)canvas.chart.destroy();
    canvas.chart=new window.Chart(canvas,{
      type:"bar",
      data:{
        labels:["Low","Medium","High","Critical"],
        datasets:[{
          label:"Alert Count",
          data:[0,0,0,0],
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
    updateSeverityChart();
  }
}
