// Owner: M4 | REST helpers
let apiBase="/api";

export async function apiRequest(endpoint,options={}){
  const response=await fetch(`${apiBase}${endpoint}`,{
    ...options,
    headers:{
      "Content-Type":"application/json",
      ...options.headers
    }
  });
  const data=await response.json().catch(()=>null);
  if(!response.ok){
    throw new Error(data?.message||`Request failed: ${response.status}`);
  }
  return data;
}

export function get(endpoint){
  return apiRequest(endpoint);
}

export function post(endpoint,data){
  return apiRequest(endpoint,{
    method:"POST",
    body:JSON.stringify(data)
  });
}

export function put(endpoint,data){
  return apiRequest(endpoint,{
    method:"PUT",
    body:JSON.stringify(data)
  });
}

export function del(endpoint){
  return apiRequest(endpoint,{
    method:"DELETE"
  });
}

export function setApiBase(url){
  apiBase=url.replace(/\/$/,"");
}
