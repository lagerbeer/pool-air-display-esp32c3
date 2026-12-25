#include "web_common.h"

const char PAGE_STYLE[] PROGMEM = R"CSS(body{background:#000;color:#0f0;font-family:monospace;padding:10px;margin:0}input,button,select{display:block;width:100%;margin:5px 0;padding:8px;box-sizing:border-box}button{background:#0f0;color:#000;border:none;font-weight:bold;cursor:pointer}.circles{display:flex;flex-wrap:wrap;justify-content:center;gap:15px;margin:20px 0}.circle{width:150px;height:150px;border:3px solid #0f0;border-radius:50%;display:flex;flex-direction:column;justify-content:center;align-items:center;background:#000;position:relative}.circle.current{border-color:#ff0;box-shadow:0 0 15px #ff0}.circle .label{color:#0f0;font-size:11px;margin-bottom:5px}.circle .temp{font-size:32px;font-weight:bold;margin:5px 0}.circle .status{font-size:9px;color:#666;margin-top:5px}.circle .badge{position:absolute;top:5px;right:5px;background:#ff0;color:#000;font-size:8px;padding:2px 5px;border-radius:3px;font-weight:bold}.form-section{background:#222;padding:15px;margin:20px 0;border-radius:10px;max-width:400px;margin-left:auto;margin-right:auto}.del{background:#f00;color:#fff;padding:4px 8px;font-size:11px;border:none;cursor:pointer;margin-top:8px}h2,h3{text-align:center}.info{color:#666;font-size:10px;text-align:center;margin-top:20px}.nav{text-align:center;color:#666;font-size:13px}.nav a{color:#0f0}label{display:block;font-size:12px;margin-top:10px}label input,label select{font-size:15px}summary{cursor:pointer;padding:10px 0;border-bottom:1px solid #444}.danger{background:#f00;color:#fff}.note{color:#999;font-size:12px;text-align:center}.saved{text-align:center;font-weight:bold})CSS";

String web_escapeHtml(const char* s) {
  String out;
  for (; *s; s++) {
    switch (*s) {
      case '&': out += "&amp;"; break;
      case '<': out += "&lt;"; break;
      case '>': out += "&gt;"; break;
      case '"': out += "&quot;"; break;
      case '\'': out += "&#39;"; break;
      default: out += *s;
    }
  }
  return out;
}
