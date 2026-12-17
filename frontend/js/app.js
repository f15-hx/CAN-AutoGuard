// Owner: M4 | Router and startup
import {renderSidebar} from "./components/Sidebar.js";
import {renderTopBar} from "./components/TopBar.js";
import {renderOverview,initOverviewCharts} from "./pages/overview.js";
import {renderAnalytics,initAnalyticsCharts} from "./pages/analytics.js";
import {renderAlerts,initAlertsCharts} from "./pages/alerts.js";
import {renderTraffic,initTraffic} from "./pages/traffic.js";
import {renderAttackLab,initAttackLab} from "./pages/attacklab.js";
import {renderSettings,initSettings} from "./pages/settings.js";

const pages={
  overview:{title:"Overview"},
  traffic:{title:"Live Traffic",content:"Live traffic page is being developed by M1."},
  alerts:{title:"Alerts"},
  attacklab:{title:"Attack Lab",content:"Attack Lab is being developed by M2."},
  analytics:{title:"Analytics"},
  settings:{title:"Settings"}
};

function renderApp(){
  const pageId=location.hash.slice(1)||"overview";
  const page=pages[pageId]||pages.overview;

  document.getElementById("sidebar").innerHTML=renderSidebar(pageId);
  document.getElementById("topbar").innerHTML=renderTopBar(page.title);

  const content=document.getElementById("page-content");

  if(pageId==="overview"){
    content.innerHTML=renderOverview();
    initOverviewCharts();
  }else if(pageId==="analytics"){
    content.innerHTML=renderAnalytics();
    initAnalyticsCharts();
  }else if(pageId==="alerts"){
    content.innerHTML=renderAlerts();
    initAlertsCharts();
  }else if(pageId==="traffic"){
    content.innerHTML=renderTraffic();
    initTraffic();
  }else if(pageId==="attacklab"){
    content.innerHTML=renderAttackLab();
    initAttackLab();
  }else if(pageId==="settings"){
    content.innerHTML=renderSettings();
    initSettings();
  }else{
    content.innerHTML=`
      <div class="page-placeholder">
        <h2>${page.title}</h2>
        <p>${page.content||"This page is under development."}</p>
      </div>
    `;
  }
}

window.addEventListener("hashchange",renderApp);
renderApp();
