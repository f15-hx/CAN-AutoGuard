// Owner: M1 | Table of CAN frames. Suspicious frames are highlighted.
import {renderStatusBadge} from "./StatusBadge.js";

export function esc(value){
  return String(value===undefined||value===null?"":value)
    .replace(/&/g,"&amp;").replace(/</g,"&lt;").replace(/>/g,"&gt;").replace(/"/g,"&quot;");
}

// "8B0A827302" -> "8B 0A 82 73 02"
export function spacedHex(hex){
  return String(hex||"").replace(/(..)(?=.)/g,"$1 ");
}

export function renderFrameTable(frames=[],selectedSeq=null,maxRows=200){
  if(!frames.length){
    return `<div class="empty-state">No frames to show. Start the simulation in BusMaster and press Connect.</div>`;
  }
  const rows=frames.slice(0,maxRows).map(f=>`
    <tr class="frame-row${f.flagged?" frame-flagged":""}${f.seq===selectedSeq?" frame-selected":""}" data-seq="${f.seq}">
      <td>${(f.timestampUs/1e6).toFixed(3)}s</td>
      <td class="mono">${esc(f.idHex)}</td>
      <td>${esc(f.name||"unknown")}</td>
      <td>${f.dlc}</td>
      <td class="mono">${esc(spacedHex(f.data))}</td>
      <td>${f.flagged?renderStatusBadge("Suspicious"):renderStatusBadge("Normal")}</td>
    </tr>`).join("");
  return `
    <div class="table-container frame-table-scroll">
      <table>
        <thead><tr><th>Time</th><th>ID</th><th>Message</th><th>DLC</th><th>Data</th><th>Status</th></tr></thead>
        <tbody>${rows}</tbody>
      </table>
    </div>`;
}
