// Automatic fallback only for a complete, validated UK postcode; never sends GPS coordinates.
.pragma library
function normalise(text) {
    var code=String(text||"").toUpperCase().replace(/\s+/g,"");
    if(!/^(?:GIR0AA|[A-Z]{1,2}[0-9][0-9A-Z]?[0-9][A-Z]{2})$/.test(code))return "";
    return code.slice(0,-3)+" "+code.slice(-3);
}
function endpoint(code) {code=normalise(code);return code?"https://api.postcodes.io/postcodes/"+encodeURIComponent(code):"";}
function point(body,expected) {
    if(typeof body!=="string"||body.length>65536)return null;
    try {
        var data=JSON.parse(body),p=data.result;
        if(data.status!==200||!p||normalise(p.postcode)!==normalise(expected)||typeof p.latitude!=="number"||typeof p.longitude!=="number"||!isFinite(p.latitude)||!isFinite(p.longitude)||p.latitude<49||p.latitude>61||p.longitude< -9||p.longitude>3)return null;
        return {name:normalise(p.postcode),lat:p.latitude,lon:p.longitude};
    }catch(e){return null;}
}
