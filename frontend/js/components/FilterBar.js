// Owner: M1
// Owner: M1 | Filter bar for the Live Traffic page: ID filter, suspicious-only, pause, clear
import {esc} from "./FrameTable.js";

export function renderFilterBar(state){
  return `
    <div class="filter-bar">
      <label>CAN ID
        <input id="tf-id" type="text" placeholder="e.g. 0x200" value="${esc(state.id)}">
      </label>
      <label class="filter-check">
        <input id="tf-flagged" type="checkbox" ${state.flaggedOnly?"checked":""}> Suspicious only
      </label>
      <button class="btn" id="tf-pause" type="button">${state.paused?"Resume":"Pause"}</button>
      <button class="btn" id="tf-clear" type="button">Clear</button>
      <span class="filter-status" id="tf-status"></span>
    </div>`;
}

// Attaches the listeners. onChange() is called whenever the user changes a filter or presses a button.
export function bindFilterBar(state,onChange){
  const id=document.getElementById("tf-id");
  const flagged=document.getElementById("tf-flagged");
  const pause=document.getElementById("tf-pause");
  const clear=document.getElementById("tf-clear");
  if(!id||!flagged||!pause||!clear)return;

  id.addEventListener("input",()=>{state.id=id.value.trim();onChange();});
  flagged.addEventListener("change",()=>{state.flaggedOnly=flagged.checked;onChange();});
  pause.addEventListener("click",()=>{
    state.paused=!state.paused;
    pause.textContent=state.paused?"Resume":"Pause";
    onChange();
  });
  clear.addEventListener("click",()=>{
    state.minSeq=state.lastSeq||0;   // hide everything received so far
    state.selected=null;
    onChange();
  });
}

export function setFilterStatus(text){
  const el=document.getElementById("tf-status");
  if(el)el.textContent=text;
}
