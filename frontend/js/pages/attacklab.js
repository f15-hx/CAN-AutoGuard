// Owner: M2
import {get,post} from "../api.js";
let timer;

export function renderAttackLab(){
  return `
    <div class="overview-page">
      <div class="overview-welcome">
        <div><h2>Attack Lab</h2><p>Sends attack commands to the BusMaster attacker node.</p></div>
        <span class="badge badge-warning">Needs BusMaster</span>
      </div>
      <div class="panel"><div class="panel-body">
        <p>Without BusMaster running, no attack traffic is generated.</p>
        <div class="traffic-filters">
          <select id="scenario"></select>
          <button id="attack-start" class="btn btn-primary">Start</button>
          <button id="attack-stop" class="btn">Stop</button>
        </div>
        <p id="attack-message"></p>
        <div class="table-container"><table>
          <thead><tr><th>Run</th><th>Scenario</th><th>State</th></tr></thead>
          <tbody id="runs-body"></tbody>
        </table></div>
      </div></div>
    </div>`;
}

export function initAttackLab(){
  clearTimeout(timer);
  const body=document.getElementById("runs-body");
  const select=document.getElementById("scenario");
  const say=t=>{document.getElementById("attack-message").textContent=t;};
  get("/attack/scenarios").then(d=>{
    select.innerHTML=d.items.map(s=>`<option>${s.scenario}</option>`).join("");
  }).catch(e=>say(e.message));
  document.getElementById("attack-start").onclick=()=>
    post("/attack/start",{scenario:select.value}).then(()=>say("Command written.")).catch(e=>say(e.message));
  document.getElementById("attack-stop").onclick=()=>
    post("/attack/stop",{}).then(()=>say("Stopped.")).catch(e=>say(e.message));
  async function refresh(){
    try{
      const d=await get("/attack/runs");
      if(!body.isConnected)return;
      body.innerHTML=d.items.map(r=>`<tr><td>${r.runId}</td><td>${r.scenario}</td><td>${r.state}</td></tr>`).join("");
    }catch{
      if(!body.isConnected)return;
    }
    timer=setTimeout(refresh,1000);
  }
  refresh();
}
