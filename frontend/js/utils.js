// Owner: M4 | Utility functions

export function formatNumber(value){
  return Number(value||0).toLocaleString();
}

export function formatPercentage(value){
  return `${Number(value||0).toFixed(1)}%`;
}

export function formatTimestamp(value){
  if(!value)return "—";
  let date=new Date(value);
  if(typeof value==="number"){
    date=new Date(value<1e12?value*1000:value);
  }
  if(isNaN(date.getTime()))return "—";
  return date.toLocaleString();
}

export function formatTime(value){
  if(!value)return "—";
  let date=new Date(value);
  if(typeof value==="number"){
    date=new Date(value<1e12?value*1000:value);
  }
  if(isNaN(date.getTime()))return "—";
  return date.toLocaleTimeString();
}

export function formatDuration(ms){
  ms=Math.max(0,Number(ms)||0);
  if(ms<1000)return `${Math.round(ms)} ms`;
  if(ms<60000)return `${(ms/1000).toFixed(1)} s`;
  let minutes=Math.floor(ms/60000);
  let seconds=Math.floor((ms%60000)/1000);
  return `${minutes}m ${seconds}s`;
}

export function formatCanId(id){
  if(id===null||id===undefined)return "—";
  let value=Number(id);
  if(!Number.isFinite(value))return String(id);
  return `0x${value.toString(16).toUpperCase().padStart(3,"0")}`;
}
