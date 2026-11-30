// Owner: M4 | Shared frontend state

const state={};
const listeners={};

export function getState(key){
  return key?state[key]:{...state};
}

export function setState(key,value){
  state[key]=value;
  notify(key);
}

export function updateState(key,updates){
  state[key]={
    ...(state[key]||{}),
    ...updates
  };
  notify(key);
}

export function subscribe(key,callback){
  if(!listeners[key]){
    listeners[key]=[];
  }
  listeners[key].push(callback);
  return ()=>{
    listeners[key]=listeners[key].filter(fn=>fn!==callback);
  };
}

function notify(key){
  if(!listeners[key])return;
  listeners[key].forEach(callback=>{
    callback(state[key]);
  });
}

export function resetState(key){
  if(key){
    delete state[key];
    notify(key);
  }else{
    Object.keys(state).forEach(item=>{
      delete state[item];
      notify(item);
    });
  }
}
