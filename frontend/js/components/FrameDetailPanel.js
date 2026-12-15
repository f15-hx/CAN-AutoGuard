// Owner: M1 | Details of the selected frame, including the alerts raised for it
import {esc,spacedHex} from "./FrameTable.js";
import {renderStatusBadge} from "./StatusBadge.js";

export function renderFrameDetail(frame,message=""){
  if(!frame){
    return `
      <div class="panel-header"><h3 class="card-title">Frame details</h3></div>
      <div class="panel-body"><div class="empty-state">${esc(message||"Click a frame to see its details.")}</div></div>`;
  }
  const alerts=(frame.alerts||[]).map(a=>`
    <li>${renderStatusBadge(a.severity)} <strong>${esc(a.detector)}</strong>
      ${a.rule?`<span class="mono">${esc(a.rule)}</span>`:""} ${esc(a.message)}</li>`).join("");
  return `
    <div class="panel-header"><h3 class="card-title">Frame #${frame.seq}</h3></div>
    <div class="panel-body frame-detail">
      <dl>
        <dt>CAN ID</dt><dd class="mono">${esc(frame.idHex)} (${frame.id})</dd>
        <dt>Message</dt><dd>${esc(frame.name||"unknown (not in vehicle.dbc)")}</dd>
        <dt>DLC</dt><dd>${frame.dlc}</dd>
        <dt>Data</dt><dd class="mono">${esc(spacedHex(frame.data))||"—"}</dd>
        <dt>Time</dt><dd>${(frame.timestampUs/1e6).toFixed(6)} s</dd>
        <dt>Status</dt><dd>${frame.flagged?renderStatusBadge("Suspicious"):renderStatusBadge("Normal")}</dd>
      </dl>
      ${alerts?`<h4>Alerts for this frame</h4><ul class="frame-alerts">${alerts}</ul>`:""}
    </div>`;
}
