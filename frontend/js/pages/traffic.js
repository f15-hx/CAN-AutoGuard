// Owner: M1
import {get} from "../api.js";
let timer;

export function renderTraffic(){
  return `
    <div class="overview-page">
      <div class="overview-welcome">
        <div><h2>Live Traffic</h2><p>Latest 50 CAN frames.</p></div>
        <span class="badge badge-info" id="traffic-state">Connecting</span>
      </div>
      <div class="panel"><div class="panel-body">
        <div class="traffic-filters">
          <input id="traffic-search" type="text" placeholder="Filter by CAN ID...">
          <label><input id="traffic-flagged" type="checkbox"> Flagged only</label>
        </div>
        <div class="table-container"><table>
          <thead><tr><th>#</th><th>Log time</th><th>CAN ID</th><th>Name</th><th>DLC</th><th>Data</th><th>Status</th></tr></thead>
          <tbody id="traffic-body"></tbody>
        </table></div>
      </div></div>
    </div>`;
}

export function initTraffic(){
  clearTimeout(timer);
  const body=document.getElementById("traffic-body");
  async function refresh(){
    try{
      const flagged=document.getElementById("traffic-flagged").checked?"&flagged=true":"";
      const data=await get("/frames?limit=50"+flagged);
      if(!body.isConnected)return;
      const q=document.getElementById("traffic-search").value.toLowerCase();
      body.innerHTML=data.items.filter(f=>f.idHex.toLowerCase().includes(q)).map(f=>`
        <tr><td>${f.seq}</td><td>${(f.timestampUs/1e6).toFixed(3)}s</td><td>${f.idHex}</td>
        <td>${f.name||"Not in DBC"}</td><td>${f.dlc}</td><td>${f.data}</td>
        <td><span class="badge ${f.flagged?"badge-warning":"badge-success"}">${f.flagged?"Flagged":"OK"}</span></td></tr>`).join("");
      document.getElementById("traffic-state").textContent="Live";
    }catch{
      if(!body.isConnected)return;
      document.getElementById("traffic-state").textContent="Offline";
    }
    timer=setTimeout(refresh,1000);
  }
  refresh();
}
