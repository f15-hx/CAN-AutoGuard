// Owner: M4
export function renderSettings(){
  return `
    <div class="overview-page">
      <div class="overview-welcome">
        <div>
          <h2>System Settings</h2>
          <p>Dashboard preferences and monitoring configuration.</p>
        </div>
        <span class="badge badge-info">Local Settings</span>
      </div>

      <div class="panel">
        <div class="panel-header">
          <h3 class="card-title">Monitoring Preferences</h3>
        </div>
        <div class="panel-body">
          <div class="settings-row">
            <div>
              <strong>CAN Monitoring</strong>
              <p>Display monitoring status on the dashboard.</p>
            </div>
            <button class="btn btn-primary settings-toggle" data-setting="monitoring">Enabled</button>
          </div>
          <div class="settings-row">
            <div>
              <strong>Auto Refresh</strong>
              <p>Refresh dashboard display preferences.</p>
            </div>
            <button class="btn btn-primary settings-toggle" data-setting="refresh">Enabled</button>
          </div>
        </div>
      </div>

      <div class="panel">
        <div class="panel-header">
          <h3 class="card-title">Alert Preferences</h3>
        </div>
        <div class="panel-body">
          <div class="settings-row">
            <div>
              <strong>Critical Alerts</strong>
              <p>Display critical severity events.</p>
            </div>
            <button class="btn btn-primary settings-toggle" data-setting="critical">Enabled</button>
          </div>
          <div class="settings-row">
            <div>
              <strong>Warning Alerts</strong>
              <p>Display warning and medium severity events.</p>
            </div>
            <button class="btn btn-primary settings-toggle" data-setting="warning">Enabled</button>
          </div>
          <div class="settings-row">
            <div>
              <strong>Informational Alerts</strong>
              <p>Display low severity events.</p>
            </div>
            <button class="btn btn-primary settings-toggle" data-setting="info">Enabled</button>
          </div>
        </div>
      </div>

      <div class="panel">
        <div class="panel-header">
          <h3 class="card-title">Dashboard Preferences</h3>
        </div>
        <div class="panel-body">
          <div class="settings-row">
            <div>
              <strong>Dashboard Theme</strong>
              <p>Current visual theme.</p>
            </div>
            <span class="badge badge-info">Dark</span>
          </div>
          <div class="settings-row">
            <div>
              <strong>Refresh Interval</strong>
              <p>Preferred dashboard refresh frequency.</p>
            </div>
            <select id="refresh-interval">
              <option value="5">5 seconds</option>
              <option value="10" selected>10 seconds</option>
              <option value="30">30 seconds</option>
              <option value="60">60 seconds</option>
            </select>
          </div>
        </div>
      </div>

      <div class="panel">
        <div class="panel-header">
          <h3 class="card-title">System Information</h3>
        </div>
        <div class="panel-body">
          <div class="settings-row">
            <strong>Project</strong>
            <span>CAN Guard</span>
          </div>
          <div class="settings-row">
            <strong>Dashboard</strong>
            <span>Frontend UI</span>
          </div>
          <div class="settings-row">
            <strong>Role</strong>
            <span>M4 — Analytics & UI</span>
          </div>
          <div class="settings-row">
            <strong>Connection</strong>
            <span class="badge badge-warning">Backend not connected</span>
          </div>
        </div>
      </div>
    </div>
  `;
}

export function initSettings(){
  document.querySelectorAll(".settings-toggle").forEach(button=>{
    button.addEventListener("click",()=>{
      const enabled=button.textContent.trim()==="Enabled";
      button.textContent=enabled?"Disabled":"Enabled";
      button.classList.toggle("btn-primary",!enabled);
    });
  });

  const interval=document.getElementById("refresh-interval");
  if(interval){
    interval.addEventListener("change",()=>{
      console.log("Selected refresh interval:",interval.value,"seconds");
    });
  }
}
