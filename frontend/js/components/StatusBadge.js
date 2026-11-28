export function renderStatusBadge(status="Unknown"){
  const value=String(status).toLowerCase();
  let type="info";
  if(value==="critical"||value==="high"||value==="danger"){
    type="danger";
  }else if(value==="warning"||value==="medium"){
    type="warning";
  }else if(value==="normal"||value==="healthy"||value==="low"||value==="success"){
    type="success";
  }
  return `<span class="badge badge-${type}">${status}</span>`;
}
