def read(p):
    with open(p, encoding="latin-1") as f:
        return f.read()

files = {}

def patch(path, anchor, new, where="before"):
    text = files.get(path) or read(path)
    if new not in text:
        if anchor not in text:
            raise SystemExit(f"STOPPED, nothing changed. Not found in {path}: {anchor}")
        repl = new + anchor if where == "before" else new
        text = text.replace(anchor, repl, 1)
    files[path] = text

h = "backend/include/Server.h"
patch(h, "#include <string>", "#include <functional>\n")
patch(h, "    Server(DetectionEngine& engine", "    function<void(httplib::Server&)> extraRoutes;\n\n")

patch("backend/src/Server.cpp", "    if (!svr->bind_to_port",
      "    if (extraRoutes)\n        extraRoutes(*svr);\n\n")

m = "backend/src/main.cpp"
patch(m, '#include "AlertManager.h"', '#include "Routes.h"\n')
old = "    Server server(engine, alerts, config.serverPort);"
patch(m, old, """    RouteContext ctx(engine, alerts, attack, dbc, *whitelistDetector, config);
""" + old + """
    server.extraRoutes = [&ctx](httplib::Server& svr)
    {
        registerFrameRoutes(svr, ctx);
        registerAttackRoutes(svr, ctx);
    };""", "replace")
patch(m, "        bool allowed = engine.processFrame(frame);",
      "        lock_guard<mutex> lock(ctx.engineMutex);\n")
patch(m, "        logger.logFrame(frame, status);",
      "        ctx.frames.add(frame, status);\n")

a = "frontend/js/app.js"
patch(a, 'import {renderSettings', 'import {renderTraffic,initTraffic} from "./pages/traffic.js";\nimport {renderAttackLab,initAttackLab} from "./pages/attacklab.js";\n')
patch(a, '  }else if(pageId==="settings"){', '''  }else if(pageId==="traffic"){
    content.innerHTML=renderTraffic();
    initTraffic();
  }else if(pageId==="attacklab"){
    content.innerHTML=renderAttackLab();
    initAttackLab();
''')

files["frontend/js/pages/traffic.js"] = r'''// Owner: M1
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
'''

files["frontend/js/pages/attacklab.js"] = r'''// Owner: M2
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
'''

for path, text in files.items():
    with open(path, "w", encoding="latin-1") as f:
        f.write(text)
print("Done:", len(files), "files updated")