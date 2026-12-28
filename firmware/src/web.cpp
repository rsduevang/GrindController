#include "device.h"
#include "ui.h"
#include "trust_profile.h"
#include "browser_session.h"
#include "vendor/password_words.h"

#include <cstdio>
#include <cstring>
#include <ctime>
#include <memory>
#include <new>
#include <cJSON.h>
#include <esp_app_desc.h>
#include <esp_https_server.h>
#include <esp_log.h>
#include <esp_random.h>
#include <esp_system.h>
#include <esp_timer.h>
#include <mbedtls/base64.h>
extern "C" {
#include <mbedtls/constant_time.h>
}
#include <mbedtls/pk.h>
#include <mbedtls/x509_crt.h>
#include <mbedtls/sha256.h>
#include <mdns.h>
#include <nvs.h>
#include <lwip/sockets.h>

namespace grind {
namespace {
struct Identity {
    uint32_t schema = 2;
    char password[25]{};
    char setupPassword[25]{};
    char certificate[1536]{};
    char key[512]{};
};
Identity identity;
struct LocalTls {
    uint32_t schema = 1;
    char certificate[1536]{};
    char ca[1536]{};
};
LocalTls localTls;
bool localTlsReady = false;
char caFingerprint[65]{};
std::atomic<uint32_t> certificateRestart{0};
struct AccessWords {
    uint32_t schema = 1;
    char browser[64]{};
    char setup[64]{};
    char hotspot[64]{};
};
AccessWords accessWords;
char authentication[128]{};
char setupAuthentication[128]{};
httpd_handle_t server = nullptr;
unsigned badLogins = 0;
int64_t loginWindow = 0;
BrowserSessions browserSessions;
SemaphoreHandle_t browserSessionMutex=nullptr;
struct SessionLock {
    bool held=true;
    SessionLock(){xSemaphoreTake(browserSessionMutex,portMAX_DELAY);}
    void release(){if(held){held=false;xSemaphoreGive(browserSessionMutex);}}
    ~SessionLock(){release();}
};

int randomBytes(void*, unsigned char* output, size_t count) {
    esp_fill_random(output, count);
    return 0;
}

bool createAccessWords() {
    nvs_handle_t store;
    if (nvs_open("grind_web", NVS_READWRITE, &store) != ESP_OK) return false;
    size_t size = sizeof(accessWords);
    const esp_err_t existing = nvs_get_blob(store, "access_words", &accessWords, &size);
    if (existing == ESP_OK) {
        const bool valid = size == sizeof(accessWords) && accessWords.schema == 1 &&
            std::memchr(accessWords.browser, 0, sizeof(accessWords.browser)) &&
            std::memchr(accessWords.setup, 0, sizeof(accessWords.setup)) &&
            std::memchr(accessWords.hotspot, 0, sizeof(accessWords.hotspot)) &&
            std::strlen(accessWords.browser) >= 16 && std::strlen(accessWords.setup) >= 16 &&
            std::strlen(accessWords.hotspot) >= 8 &&
            std::strcmp(accessWords.browser, accessWords.setup) &&
            std::strcmp(accessWords.browser, accessWords.hotspot) &&
            std::strcmp(accessWords.setup, accessWords.hotspot);
        nvs_close(store);
        return valid;
    }
    if (existing != ESP_ERR_NVS_NOT_FOUND) { nvs_close(store); return false; }
    accessWords = AccessWords{};
    auto choose = [](unsigned count) {
        uint32_t random;
        const uint32_t limit = UINT32_MAX - (UINT32_MAX % count);
        do { random = esp_random(); } while (random >= limit);
        return random % count;
    };
    for (char* output : {accessWords.browser, accessWords.setup, accessWords.hotspot}) {
        const unsigned count = output == accessWords.hotspot ? 1 : 4;
        size_t used = 0;
        do {
            used = 0;
            for (unsigned index = 0; index < count; ++index) {
                // The simple hotspot word has at least six letters so its two
                // digits always meet WPA2's eight-character minimum.
                const char* word;
                do { word = passwordWords[choose(sizeof(passwordWords) / sizeof(*passwordWords))]; }
                while (count == 1 && std::strlen(word) < 6);
                used += std::snprintf(output + used, 64 - used, "%s%s", index ? "-" : "", word);
            }
            std::snprintf(output + used, 64 - used, "%02u", static_cast<unsigned>(choose(100)));
        } while ((output == accessWords.setup && !std::strcmp(output, accessWords.browser)) ||
                 (output == accessWords.hotspot && (!std::strcmp(output, accessWords.browser) || !std::strcmp(output, accessWords.setup))));
    }
    // Separate record preserves the device TLS identity and permits rollback to
    // older firmware without rewriting its historical identity layout.
    const bool saved = nvs_set_blob(store, "access_words", &accessWords, sizeof(accessWords)) == ESP_OK && nvs_commit(store) == ESP_OK;
    nvs_close(store);
    return saved;
}

bool createIdentity() {
    nvs_handle_t store;
    if (nvs_open("grind_web", NVS_READWRITE, &store) != ESP_OK) return false;
    size_t size = sizeof(identity);
    esp_err_t existing = nvs_get_blob(store, "identity", &identity, &size);
    if (existing == ESP_OK && size == sizeof(identity) && identity.schema == 2 &&
        std::memchr(identity.certificate, 0, sizeof(identity.certificate)) && std::memchr(identity.key, 0, sizeof(identity.key))) {
        nvs_close(store);
        return true;
    }
    if (existing != ESP_ERR_NVS_NOT_FOUND) { nvs_close(store); return false; }
    identity = Identity{};
    mbedtls_pk_context key;
    mbedtls_pk_init(&key);
    mbedtls_x509write_cert certificate;
    mbedtls_x509write_crt_init(&certificate);
    int error = mbedtls_pk_setup(&key, mbedtls_pk_info_from_type(MBEDTLS_PK_ECKEY));
    if (!error) error = mbedtls_ecp_gen_key(MBEDTLS_ECP_DP_SECP256R1, mbedtls_pk_ec(key), randomBytes, nullptr);
    if (!error) error = mbedtls_pk_write_key_pem(&key, reinterpret_cast<unsigned char*>(identity.key), sizeof(identity.key));
    mbedtls_x509write_crt_set_version(&certificate, MBEDTLS_X509_CRT_VERSION_3);
    mbedtls_x509write_crt_set_md_alg(&certificate, MBEDTLS_MD_SHA256);
    mbedtls_x509write_crt_set_subject_key(&certificate, &key);
    mbedtls_x509write_crt_set_issuer_key(&certificate, &key);
    char subject[80];
    std::snprintf(subject, sizeof(subject), "CN=%s", deviceName);
    if (!error) error = mbedtls_x509write_crt_set_subject_name(&certificate, subject);
    if (!error) error = mbedtls_x509write_crt_set_issuer_name(&certificate, subject);
    unsigned char serial[16];
    esp_fill_random(serial, sizeof(serial));
    serial[0] &= 0x7f;
    if (!error) error = mbedtls_x509write_crt_set_serial_raw(&certificate, serial, sizeof(serial));
    if (!error) error = mbedtls_x509write_crt_set_validity(&certificate, "20260101000000", "20360101000000");
    if (!error) error = mbedtls_x509write_crt_set_basic_constraints(&certificate, 1, 0);
    if (!error) error = mbedtls_x509write_crt_set_key_usage(&certificate, MBEDTLS_X509_KU_DIGITAL_SIGNATURE | MBEDTLS_X509_KU_KEY_CERT_SIGN);
    // SAN contains the stable DHCP name and setup AP address.
    unsigned char san[96] = {0x30, 0, 0x82, 0};
    const size_t nameLength = std::strlen(deviceName);
    san[3] = nameLength;
    std::memcpy(san + 4, deviceName, nameLength);
    unsigned char address[] = {0x87, 4, 192, 168, 4, 1};
    std::memcpy(san + 4 + nameLength, address, sizeof(address));
    san[1] = 2 + nameLength + sizeof(address);
    if (!error) error = mbedtls_x509write_crt_set_extension(&certificate, "\x55\x1d\x11", 3, 0, san, 4 + nameLength + sizeof(address));
    if (!error) error = mbedtls_x509write_crt_pem(&certificate, reinterpret_cast<unsigned char*>(identity.certificate), sizeof(identity.certificate), randomBytes, nullptr);
    mbedtls_x509write_crt_free(&certificate);
    mbedtls_pk_free(&key);
    bool saved = !error && nvs_set_blob(store, "identity", &identity, sizeof(identity)) == ESP_OK && nvs_commit(store) == ESP_OK;
    nvs_close(store);
    return saved;
}

bool matchesServerKey(const char* certificate) {
    mbedtls_x509_crt parsed; mbedtls_x509_crt_init(&parsed);
    mbedtls_pk_context key; mbedtls_pk_init(&key);
    int error=mbedtls_x509_crt_parse(&parsed,reinterpret_cast<const uint8_t*>(certificate),std::strlen(certificate)+1);
    if(!error)error=mbedtls_pk_parse_key(&key,reinterpret_cast<const uint8_t*>(identity.key),std::strlen(identity.key)+1,nullptr,0,randomBytes,nullptr);
    if(!error)error=mbedtls_pk_check_pair(&parsed.pk,&key,randomBytes,nullptr);
    mbedtls_pk_free(&key); mbedtls_x509_crt_free(&parsed);
    return error==0;
}
size_t caDer(const char* pem,uint8_t* output,size_t capacity) {
    constexpr char begin[]="-----BEGIN CERTIFICATE-----";
    const char* start=std::strstr(pem,begin);
    if(!start)return 0;
    start+=sizeof(begin)-1;
    const char* end=std::strstr(start,"-----END CERTIFICATE-----");
    if(!end)return 0;
    char encoded[1536];size_t count=0;
    for(;start<end;++start)if(*start!='\r'&&*start!='\n'&&*start!=' '){if(count>=sizeof(encoded))return 0;encoded[count++]=*start;}
    size_t length=0;
    if(mbedtls_base64_decode(output,capacity,&length,reinterpret_cast<const uint8_t*>(encoded),count)!=0)return 0;
    return length;
}
void loadLocalTls() {
    nvs_handle_t store;
    if(nvs_open("grind_web",NVS_READONLY,&store)!=ESP_OK)return;
    size_t size=sizeof(localTls);
    const bool read=nvs_get_blob(store,"local_tls",&localTls,&size)==ESP_OK;
    nvs_close(store);
    localTlsReady=read && size==sizeof(localTls) && localTls.schema==1 &&
        std::memchr(localTls.certificate,0,sizeof(localTls.certificate)) && std::memchr(localTls.ca,0,sizeof(localTls.ca)) && matchesServerKey(localTls.certificate);
    if(localTlsReady) {
        uint8_t der[1024],hash[32];const size_t length=caDer(localTls.ca,der,sizeof(der));
        if(length && mbedtls_sha256(der,length,hash,0)==0)
            for(unsigned i=0;i<32;++i)std::snprintf(caFingerprint+i*2,3,"%02x",hash[i]);
    }
}

bool setupInterface(httpd_req_t* request) {
    sockaddr_storage local{};
    socklen_t addressLength = sizeof(local);
    bool setup = true;
    if (getsockname(httpd_req_to_sockfd(request), reinterpret_cast<sockaddr*>(&local), &addressLength) == 0) {
        if (local.ss_family == AF_INET) {
            setup = reinterpret_cast<const sockaddr_in*>(&local)->sin_addr.s_addr == htonl(0xc0a80401);
        }
#if LWIP_IPV6
        else if (local.ss_family == AF_INET6) {
            // ESP HTTPS uses a dual-stack listener: IPv4 clients can have an
            // IPv4-mapped IPv6 local address, including on the setup interface.
            const auto* address = reinterpret_cast<const sockaddr_in6*>(&local);
            const uint8_t expected[] = {0,0,0,0,0,0,0,0,0,0,0xff,0xff,192,168,4,1};
            setup = std::memcmp(&address->sin6_addr, expected, sizeof(expected)) == 0;
        }
#endif
    }
    return setup;
}
void loadBrowserSessions() {
    uint8_t digest[32];
    mbedtls_sha256(reinterpret_cast<const uint8_t*>(accessWords.browser),std::strlen(accessWords.browser),digest,0);
    nvs_handle_t store;
    if(nvs_open("grind_web",NVS_READONLY,&store)==ESP_OK) {
        size_t size=sizeof(browserSessions);
        const bool valid=nvs_get_blob(store,"sessions",&browserSessions,&size)==ESP_OK &&
            size==sizeof(browserSessions) && browserSessions.schema==1 &&
            mbedtls_ct_memcmp(digest,browserSessions.ownerDigest,32)==0;
        if(!valid)browserSessions=BrowserSessions{};
        nvs_close(store);
    }
    std::memcpy(browserSessions.ownerDigest,digest,32);
}
bool saveBrowserSessions(const BrowserSessions& next) {
    nvs_handle_t store;
    if(nvs_open("grind_web",NVS_READWRITE,&store)!=ESP_OK)return false;
    const bool saved=nvs_set_blob(store,"sessions",&next,sizeof(next))==ESP_OK && nvs_commit(store)==ESP_OK;
    nvs_close(store);
    if(saved)browserSessions=next;
    return saved;
}
int browserSessionIndexUnlocked(httpd_req_t* request) {
    if(setupInterface(request))return -1;
    char cookie[1024];uint8_t token[32],digest[32];
    const size_t length=httpd_req_get_hdr_value_len(request,"Cookie");
    if(!length || length>=sizeof(cookie) || httpd_req_get_hdr_value_str(request,"Cookie",cookie,sizeof(cookie))!=ESP_OK ||
       !readBrowserCookie(cookie,token))return -1;
    const bool hashed=mbedtls_sha256(token,sizeof(token),digest,0)==0;
    eraseSecret(token,sizeof(token));eraseSecret(cookie,sizeof(cookie));
    if(!hashed)return -1;
    const int64_t now=std::time(nullptr);
    for(unsigned index=0;index<8;++index)
        if(sessionAlive(browserSessions.entries[index],now) && mbedtls_ct_memcmp(digest,browserSessions.entries[index].digest,32)==0)return index;
    return -1;
}
int browserSessionIndex(httpd_req_t* request) {
    if(!browserSessionMutex)return -1;
    SessionLock lock;
    return browserSessionIndexUnlocked(request);
}
bool basicAuthorized(httpd_req_t* request) {
    char value[128]{};
    const char* expected = setupInterface(request) ? setupAuthentication : authentication;
    const size_t length=httpd_req_get_hdr_value_len(request,"Authorization");
    const bool valid=length==std::strlen(expected) && length<sizeof(value) &&
        httpd_req_get_hdr_value_str(request,"Authorization",value,sizeof(value))==ESP_OK &&
        mbedtls_ct_memcmp(value,expected,length)==0;
    eraseSecret(value,sizeof(value));
    return valid;
}
bool authorized(httpd_req_t* request) {
    if(browserSessionIndex(request)>=0)return true;
    if(!setupInterface(request) && httpd_req_get_hdr_value_len(request,"Cookie") &&
       !httpd_req_get_hdr_value_len(request,"Authorization") && !sessionClockReady(std::time(nullptr))) {
        httpd_resp_set_status(request,"503 Service Unavailable");
        httpd_resp_sendstr(request,"Clock synchronization pending; remembered login will resume");
        return false;
    }
    const int64_t now = esp_timer_get_time();
    if (now - loginWindow > 60000000) { badLogins = 0; loginWindow = now; }
    if (badLogins >= 10) { httpd_resp_set_status(request, "429 Too Many Requests"); httpd_resp_sendstr(request, "Try again in one minute"); return false; }
    if(basicAuthorized(request))return true;
    ++badLogins;
    httpd_resp_set_status(request, "401 Unauthorized");
    httpd_resp_send(request, "Sign in as owner with the device setup password", HTTPD_RESP_USE_STRLEN);
    return false;
}

void secureHeaders(httpd_req_t* request) {
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");
    httpd_resp_set_hdr(request, "X-Content-Type-Options", "nosniff");
    httpd_resp_set_hdr(request, "X-Frame-Options", "DENY");
    httpd_resp_set_hdr(request, "Connection", "close");
    httpd_resp_set_hdr(request, "Referrer-Policy", "no-referrer");
}
esp_err_t browserLogin(httpd_req_t* request) {
    secureHeaders(request);
    if(!authorized(request))return ESP_OK;
    char header[8]{};
    if(httpd_req_get_hdr_value_str(request,"X-Grind-Request",header,sizeof(header))!=ESP_OK || std::strcmp(header,"1"))
        return httpd_resp_send_err(request,HTTPD_403_FORBIDDEN,"Request header required");
    if(setupInterface(request))return httpd_resp_send_err(request,HTTPD_403_FORBIDDEN,"Remembered login is only for the normal page");
    if(request->content_len>32)return httpd_resp_send_err(request,HTTPD_400_BAD_REQUEST,"Unexpected request body");
    char body[32];size_t received=0;
    while(received<static_cast<size_t>(request->content_len)) {
        const int count=httpd_req_recv(request,body+received,request->content_len-received);
        if(count<=0)return ESP_FAIL;
        received+=count;
    }
    SessionLock lock;
    const int existing=browserSessionIndexUnlocked(request);
    // Recheck under the renewal lock: OLED revocation must not be undone by
    // a cookie-only request that was authorized before the confirmation.
    if(existing<0 && !basicAuthorized(request)) {
        lock.release();
        return httpd_resp_send_err(request,HTTPD_401_UNAUTHORIZED,"Sign in again");
    }
    if(std::strcmp(request->uri,"/api/logout")==0) {
        httpd_resp_set_hdr(request,"Set-Cookie","__Host-gc_owner=; Path=/; Max-Age=0; Secure; HttpOnly; SameSite=Strict");
        const int index=existing;
        if(index>=0) {
            BrowserSessions next=browserSessions;next.entries[index]=BrowserSession{};
            if(!saveBrowserSessions(next))return httpd_resp_send_err(request,HTTPD_500_INTERNAL_SERVER_ERROR,"Sign-out could not be saved");
        }
        lock.release();
        return httpd_resp_sendstr(request,"Signed out");
    }
    const int64_t now=std::time(nullptr);
    if(!sessionClockReady(now)) {
        lock.release();
        httpd_resp_set_status(request,"503 Service Unavailable");
        return httpd_resp_sendstr(request,"Clock not ready; sign-in cannot be remembered yet");
    }
    uint8_t token[32];esp_fill_random(token,sizeof(token));
    BrowserSessions next=browserSessions;
    unsigned slot=existing>=0?static_cast<unsigned>(existing):0;
    for(unsigned index=0;existing<0 && index<8;++index) {
        if(!sessionAlive(next.entries[index],now)){slot=index;break;}
        if(next.entries[index].expires<next.entries[slot].expires)slot=index;
    }
    next.entries[slot].issued=now;next.entries[slot].expires=now+browserSessionSeconds;
    const bool hashed=mbedtls_sha256(token,sizeof(token),next.entries[slot].digest,0)==0;
    char value[65];
    for(unsigned index=0;index<32;++index)std::snprintf(value+index*2,3,"%02x",token[index]);
    eraseSecret(token,sizeof(token));
    if(!hashed || !saveBrowserSessions(next)) {
        eraseSecret(value,sizeof(value));
        return httpd_resp_send_err(request,HTTPD_500_INTERNAL_SERVER_ERROR,"Remembered login could not be saved");
    }
    lock.release();
    char cookie[192];std::snprintf(cookie,sizeof(cookie),"__Host-gc_owner=%s; Path=/; Max-Age=2592000; Secure; HttpOnly; SameSite=Strict",value);
    httpd_resp_set_hdr(request,"Set-Cookie",cookie);
    const esp_err_t sent=httpd_resp_sendstr(request,"Browser remembered for 30 days");
    eraseSecret(value,sizeof(value));eraseSecret(cookie,sizeof(cookie));
    return sent;
}

constexpr char page[] = R"HTML(<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1"><title>GrindController</title><style>
body{font-family:system-ui;max-width:740px;margin:40px auto;padding:0 20px;background:#f6f3eb;color:#243426}h1{font-size:30px}section{background:white;border:1px solid #d5dacd;border-radius:12px;padding:20px;margin:16px 0}label{display:block;margin:12px 0}input,button,select{font:inherit;padding:10px;border:1px solid #899783;border-radius:6px}input{display:block;box-sizing:border-box;width:100%;margin-top:5px}button{background:#274c38;color:white;cursor:pointer}pre{white-space:pre-wrap;line-height:1.6}#notice{min-height:1.5em}</style>
<h1>GrindController</h1><section><h2>Trust this controller</h2><p><a href="/iphone.mobileconfig">Download certificate for iPhone / iPad</a></p><p><a href="/ca.crt">Download certificate for Android / Windows</a></p><p>iPhone: install under Settings → Profile Downloaded, then enable GrindController Local CA under General → About → Certificate Trust Settings.</p><p>Before enabling trust, compare the certificate fingerprint with the OLED: Settings → Web access → Certificate trust. This download contains only the public certificate.</p></section><section id="signin"><h2>Owner sign-in</h2><form id="login"><label>User:<input name="username" value="owner" autocomplete="username" required></label><label>Pass:<input name="password" type="password" autocomplete="current-password" required></label><button>Sign in</button></form></section><main id="protected" hidden><section><h2>Connection status</h2><pre id="status">Connecting…</pre></section>
<section><h2>Wi-Fi</h2><form id="wifi"><label>Network name<input name="ssid" maxlength="32" required autocomplete="off"></label><label>Network password<input name="password" type="password" minlength="8" maxlength="63" required autocomplete="new-password"></label><button>Connect both boards</button></form><p>Both connections are tested before replacing the S3's saved network. If setup fails, its previous connection is restored.</p><button id="setup">Open protected setup hotspot for 10 minutes</button></section>
<section><h2>Firmware updates</h2><label>Allow Firmware Update <select id="permission"><option value="yes">Yes</option><option value="no">No</option></select></label><p>Updates install automatically while idle. The water scale updates first, followed by the controller after the scale reconnects.</p></section><p id="notice" role="status"></p>
<section><h2>Wi-Fi recovery</h2><button id="reset-wifi">Reset paired Wi-Fi setup</button><p>This clears only the saved Wi-Fi connection on both boards. The paired identity, browser passwords and firmware remain stored. Join the protected setup hotspot to configure Wi-Fi again.</p></section><section id="browser-session"><p id="remembered">Normal sign-in remembers this browser for 30 days.</p><button id="logout">Sign out of this browser</button></section></main><p id="login-notice" role="status"></p>
<script>
let authorization='',session=false,renewAt=0,remembering=false;const setupContext=location.hostname==='192.168.4.1';const notice=document.querySelector('#notice');const authHeaders=()=>authorization?{Authorization:authorization}:{};document.querySelector('#browser-session').hidden=setupContext;async function post(path,body){const r=await fetch(path,{method:'POST',credentials:'same-origin',headers:{...authHeaders(),'Content-Type':'application/json','X-Grind-Request':'1'},body:JSON.stringify(body)});const text=await r.text();notice.textContent=text;if(!r.ok)throw Error(text)}
document.querySelector('#wifi').onsubmit=async e=>{e.preventDefault();const f=e.target;try{await post('/api/wifi',{ssid:f.ssid.value,password:f.password.value});f.password.value=''}catch(e){notice.textContent=e.message}};
document.querySelector('#setup').onclick=()=>post('/api/setup',{}).catch(e=>notice.textContent=e.message);
document.querySelector('#reset-wifi').onclick=()=>{if(confirm('Clear the saved Wi-Fi connection on both boards? You will need to join the protected setup hotspot.'))post('/api/reset-wifi',{confirm:'reset paired wifi'}).catch(e=>notice.textContent=e.message)};
document.querySelector('#permission').onchange=e=>post('/api/permission',{allow:e.target.value==='yes'}).catch(e=>notice.textContent=e.message);
async function refresh(quiet=false){if(!authorization&&!session)return false;try{const r=await fetch('/api/status',{credentials:'same-origin',cache:'no-store',headers:authHeaders()});if(!r.ok){if(r.status>=500){document.querySelector('#login-notice').textContent='Controller is reconnecting�';return false}authorization='';session=false;document.querySelector('#signin').hidden=false;document.querySelector('#protected').hidden=true;if(quiet)return false;throw Error('Sign-in failed. Check the password shown on the display.')}const s=await r.json();document.querySelector('#signin').hidden=true;document.querySelector('#protected').hidden=false;document.querySelector('#login-notice').textContent='';document.querySelector('#status').textContent=`GrindControllerS3\nWi-Fi: ${s.ssid||'Disconnected'}\nIP: ${s.ip||'Unavailable'}\nVersion: ${s.version}\n\nGrindControllerC3\nWi-Fi: ${s.peer_online?s.peer.ssid:'Disconnected'}\nIP: ${s.peer_online?s.peer.ip:'Unavailable'}\nVersion: ${s.peer.version||'Unknown'}\n\n${s.setup}\nOTA: ${s.ota} (${s.progress}%)`;if(document.activeElement.id!=='permission')document.querySelector('#permission').value=s.allow?'yes':'no';if(session&&!setupContext&&!remembering&&Date.now()>=renewAt)await rememberBrowser();return true}catch(e){document.querySelector('#login-notice').textContent=e.message;return false}}setInterval(()=>refresh(),3000);
async function rememberBrowser(){if(remembering)return;remembering=true;renewAt=Date.now()+60000;try{const r=await fetch('/api/session',{method:'POST',credentials:'same-origin',headers:{...authHeaders(),'X-Grind-Request':'1'}});if(!r.ok)throw Error(await r.text());const probe=await fetch('/api/status',{credentials:'same-origin',cache:'no-store',headers:{}});if(!probe.ok)throw Error('This browser did not save its login cookie');session=true;authorization='';renewAt=Date.now()+86400000;document.querySelector('#remembered').textContent='This browser is remembered for 30 days. Returning renews the 30 days.'}catch(e){document.querySelector('#remembered').textContent='Signed in, but not remembered: '+e.message}finally{remembering=false}}
async function signIn(){if(await refresh()&&!setupContext)await rememberBrowser()}
document.querySelector('#login').onsubmit=e=>{e.preventDefault();authorization='Basic '+btoa(e.target.username.value+':'+e.target.password.value);e.target.password.value='';signIn()};
document.querySelector('#logout').onclick=async()=>{try{await post('/api/logout',{});authorization='';session=false;document.querySelector('#signin').hidden=false;document.querySelector('#protected').hidden=true;document.querySelector('#login-notice').textContent='Signed out of this browser.'}catch(e){notice.textContent=e.message}};
{const qr=new URLSearchParams(location.hash.slice(1));history.replaceState(null,'',location.pathname);const scope=qr.get('s')||'setup';if(((setupContext&&scope==='setup')||(!setupContext&&scope==='owner'))&&qr.get('u')==='owner'&&qr.get('p')){authorization='Basic '+btoa('owner:'+qr.get('p'));qr.delete('p');signIn()}else if(!setupContext){session=true;refresh(true)}}
</script></html>)HTML";

esp_err_t root(httpd_req_t* request) {
    secureHeaders(request);
    // Public static sign-in shell. Every status/configuration API still requires
    // the correct interface-specific owner credential.
    httpd_resp_set_type(request, "text/html; charset=utf-8");
    httpd_resp_set_hdr(request, "Content-Security-Policy", "default-src 'self'; script-src 'unsafe-inline'; style-src 'unsafe-inline'; frame-ancestors 'none'; form-action 'self'");
    return httpd_resp_send(request, page, sizeof(page) - 1);
}

esp_err_t status(httpd_req_t* request) {
    secureHeaders(request);
    if (!authorized(request)) return ESP_OK;
    char ssid[33], ip[16];
    networkIdentity(ssid, sizeof(ssid), ip, sizeof(ip));
    PeerStatus peer;
    bool online = peerSnapshot(peer);
    cJSON* result = cJSON_CreateObject();
    cJSON_AddStringToObject(result, "ssid", ssid);
    cJSON_AddStringToObject(result, "ip", ip);
    cJSON_AddStringToObject(result, "version", esp_app_get_description()->version);
    cJSON_AddBoolToObject(result, "peer_online", online);
    cJSON_AddBoolToObject(result, "allow", allowUpdate);
    cJSON_AddBoolToObject(result, "hotspot", setupHotspot());
    cJSON_AddStringToObject(result, "setup", wifiSetupState());
    cJSON_AddStringToObject(result, "ota", otaState());
    cJSON_AddBoolToObject(result, "update_screen", updateScreenActive());
    cJSON_AddStringToObject(result, "display_font", displayFontName());
    cJSON_AddStringToObject(result, "menu", menuScreenName());
    cJSON_AddNumberToObject(result, "menu_selection", menuSelection());
    cJSON_AddStringToObject(result, "browser_url", normalBrowserUrl());
    cJSON_AddBoolToObject(result, "local_certificate", localTlsReady);
    cJSON_AddBoolToObject(result, "font_preview", displayFontPreview());
    cJSON_AddNumberToObject(result, "progress", updateProgress);
    cJSON* remote = cJSON_AddObjectToObject(result, "peer");
    cJSON_AddStringToObject(remote, "ssid", peer.ssid);
    cJSON_AddStringToObject(remote, "ip", peer.ip);
    cJSON_AddStringToObject(remote, "version", peer.version);
    cJSON_AddBoolToObject(remote, "healthy", peer.healthy);
    cJSON_AddBoolToObject(remote, "allow", peer.allowed);
    char* json = cJSON_PrintUnformatted(result);
    cJSON_Delete(result);
    if (!json) return httpd_resp_send_err(request, HTTPD_500_INTERNAL_SERVER_ERROR, "Memory unavailable");
    httpd_resp_set_type(request, "application/json");
    esp_err_t error = httpd_resp_send(request, json, HTTPD_RESP_USE_STRLEN);
    cJSON_free(json);
    return error;
}

esp_err_t change(httpd_req_t* request) {
    secureHeaders(request);
    if (!authorized(request)) return ESP_OK;
    char header[40]{};
    if (httpd_req_get_hdr_value_str(request, "X-Grind-Request", header, sizeof(header)) != ESP_OK || std::strcmp(header, "1"))
        return httpd_resp_send_err(request, HTTPD_403_FORBIDDEN, "Request header required");
    // A non-simple custom header prevents cross-origin browser POSTs. No CORS or
    // OPTIONS handler is provided, and all operations also require owner auth.
    if (request->content_len < 2 || request->content_len > 512) return httpd_resp_send_err(request, HTTPD_400_BAD_REQUEST, "Invalid request size");
    char body[513]{};
    size_t received = 0;
    while (received < request->content_len) {
        int count = httpd_req_recv(request, body + received, request->content_len - received);
        if (count <= 0) return ESP_FAIL;
        received += count;
    }
    cJSON* parsed = cJSON_Parse(body);
    std::memset(body, 0, sizeof(body));
    bool accepted = false;
    if (cJSON_IsObject(parsed) && std::strcmp(request->uri, "/api/display") == 0) {
        cJSON* font = cJSON_GetObjectItemCaseSensitive(parsed, "font");
        cJSON* preview = cJSON_GetObjectItemCaseSensitive(parsed, "preview");
        accepted = cJSON_IsString(font) && cJSON_IsBool(preview) && configureDisplay(font->valuestring, cJSON_IsTrue(preview));
    } else if (cJSON_IsObject(parsed) && std::strcmp(request->uri, "/api/permission") == 0) {
        cJSON* allowed = cJSON_GetObjectItemCaseSensitive(parsed, "allow");
        accepted = cJSON_IsBool(allowed) && setUpdatePermission(cJSON_IsTrue(allowed));
    } else if (cJSON_IsObject(parsed) && std::strcmp(request->uri, "/api/setup") == 0) {
        openSetupHotspot();
        accepted = true;
    } else if (cJSON_IsObject(parsed) && std::strcmp(request->uri, "/api/reset-wifi") == 0) {
        cJSON* confirmation = cJSON_GetObjectItemCaseSensitive(parsed, "confirm");
        accepted = cJSON_IsString(confirmation) && std::strcmp(confirmation->valuestring, "reset paired wifi") == 0 && queueNetworkReset();
    } else if (cJSON_IsObject(parsed) && std::strcmp(request->uri, "/api/wifi") == 0) {
        cJSON* ssid = cJSON_GetObjectItemCaseSensitive(parsed, "ssid");
        cJSON* password = cJSON_GetObjectItemCaseSensitive(parsed, "password");
        if (cJSON_IsString(ssid) && cJSON_IsString(password) && std::strlen(ssid->valuestring) > 0 &&
            std::strlen(ssid->valuestring) <= 32 && std::strlen(password->valuestring) >= 8 && std::strlen(password->valuestring) <= 63) {
            WifiRequest candidate;
            std::strcpy(candidate.ssid, ssid->valuestring);
            std::strcpy(candidate.password, password->valuestring);
            candidate.id = esp_random();
            accepted = queueWifi(candidate);
            eraseSecret(&candidate, sizeof(candidate));
        }
        if (cJSON_IsString(password)) std::memset(password->valuestring, 0, std::strlen(password->valuestring));
    }
    cJSON_Delete(parsed);
    if (!accepted) return httpd_resp_send_err(request, HTTPD_400_BAD_REQUEST, "Invalid input or device busy");
    return httpd_resp_send(request, "Request accepted", HTTPD_RESP_USE_STRLEN);
}

esp_err_t certificateChange(httpd_req_t* request) {
    secureHeaders(request);
    if(!authorized(request))return ESP_OK;
    char header[8]{};
    if(httpd_req_get_hdr_value_str(request,"X-Grind-Request",header,sizeof(header))!=ESP_OK || std::strcmp(header,"1"))
        return httpd_resp_send_err(request,HTTPD_403_FORBIDDEN,"Request header required");
    if(request->content_len<2 || request->content_len>4096)return httpd_resp_send_err(request,HTTPD_400_BAD_REQUEST,"Invalid certificate payload");
    std::unique_ptr<char[]> body(new(std::nothrow) char[request->content_len+1]);
    if(!body)return ESP_ERR_NO_MEM;
    size_t read=0;
    while(read<request->content_len) {
        const int count=httpd_req_recv(request,body.get()+read,request->content_len-read);
        if(count<=0)return ESP_FAIL;
        read+=count;
    }
    body[read]=0;
    cJSON* parsed=cJSON_Parse(body.get());
    const cJSON* certificate=cJSON_GetObjectItemCaseSensitive(parsed,"certificate");
    const cJSON* ca=cJSON_GetObjectItemCaseSensitive(parsed,"ca");
    const bool saved=cJSON_IsString(certificate) && cJSON_IsString(ca) && installOwnerCertificate(certificate->valuestring,ca->valuestring);
    cJSON_Delete(parsed);
    if(!saved)return httpd_resp_send_err(request,HTTPD_400_BAD_REQUEST,"Invalid certificate or device busy");
    return httpd_resp_sendstr(request,"Certificate installed; restarting");
}
esp_err_t caDownload(httpd_req_t* request) {
    secureHeaders(request);
    uint8_t der[1024];const size_t length=caDer(ownerCaCertificate(),der,sizeof(der));
    if(!length)return httpd_resp_send_err(request,HTTPD_404_NOT_FOUND,"Local CA not provisioned");
    httpd_resp_set_type(request,"application/x-x509-ca-cert");
    httpd_resp_set_hdr(request,"Content-Disposition","attachment; filename=GrindController-Local-CA.cer");
    return httpd_resp_send(request,reinterpret_cast<const char*>(der),length);
}
esp_err_t iphoneProfile(httpd_req_t* request) {
    secureHeaders(request);
    uint8_t der[1024];
    const size_t length=caDer(ownerCaCertificate(),der,sizeof(der));
    if(!length || std::strlen(ownerCaFingerprint())!=64)
        return httpd_resp_send_err(request,HTTPD_404_NOT_FOUND,"Local CA not provisioned");
    char encoded[1400];size_t encodedLength=0;
    if(mbedtls_base64_encode(reinterpret_cast<uint8_t*>(encoded),sizeof(encoded),&encodedLength,der,length)!=0)
        return httpd_resp_send_err(request,HTTPD_500_INTERNAL_SERVER_ERROR,"Certificate encoding failed");
    encoded[encodedLength]=0;
    std::unique_ptr<char[]> profile(new(std::nothrow) char[4096]);
    if(!profile || !buildTrustProfile(encoded,ownerCaFingerprint(),profile.get(),4096))
        return httpd_resp_send_err(request,HTTPD_500_INTERNAL_SERVER_ERROR,"Profile unavailable");
    httpd_resp_set_type(request,"application/x-apple-aspen-config");
    httpd_resp_set_hdr(request,"Content-Disposition","attachment; filename=\"GrindController-Local-HTTPS.mobileconfig\"");
    return httpd_resp_sendstr(request,profile.get());
}
} // namespace

const char* ownerPassword() { return accessWords.browser; }
bool signOutAllBrowsers() {
    if(!controller || !browserSessionMutex)return false;
    SessionLock lock;
    BrowserSessions cleared;
    std::memcpy(cleared.ownerDigest,browserSessions.ownerDigest,sizeof(cleared.ownerDigest));
    return saveBrowserSessions(cleared);
}
const char* setupPassword() { return accessWords.setup; }
const char* hotspotPassword() { return accessWords.hotspot; }
const char* ownerCertificate() { return localTlsReady ? localTls.certificate : identity.certificate; }
const char* normalBrowserUrl() { return "https://gc-s3.local/"; }
const char* ownerCaCertificate() { return localTlsReady ? localTls.ca : ""; }
const char* ownerCaFingerprint() { return caFingerprint; }
bool installOwnerCertificate(const char* certificate,const char* ca) {
    if(!controller || wifiSetupBusy() || !uiAllowsUpdate() ||
       std::strlen(certificate)>=sizeof(localTls.certificate) || std::strlen(ca)>=sizeof(localTls.ca) || !matchesServerKey(certificate))return false;
    if(updating.exchange(true))return false;
    auto* next=new(std::nothrow) LocalTls{};
    if(!next){updating=false;return false;}
    std::strcpy(next->certificate,certificate);std::strcpy(next->ca,ca);
    uint8_t der[1024];
    if(!caDer(ca,der,sizeof(der))){delete next;updating=false;return false;}
    nvs_handle_t store;
    bool saved=false;
    if(nvs_open("grind_web",NVS_READWRITE,&store)==ESP_OK) {
        saved=nvs_set_blob(store,"local_tls",next,sizeof(*next))==ESP_OK && nvs_commit(store)==ESP_OK;
        nvs_close(store);
    }
    delete next;
    if(saved)certificateRestart=static_cast<uint32_t>(esp_timer_get_time()/1000+700)|1u;
    else updating=false;
    return saved;
}
void ownerCredentials() {
    // Explicit local USB retrieval only. Never sent to ESP_LOG or an HTTP response.
    if (!controller || !accessWords.browser[0]) return;
    cJSON* root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "owner_password", accessWords.browser);
    cJSON_AddStringToObject(root, "setup_password", accessWords.setup);
    cJSON_AddStringToObject(root, "hotspot_password", accessWords.hotspot);
    cJSON_AddStringToObject(root, "certificate", ownerCertificate());
    char* text = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    if (text) { std::printf("OWNER %s\n", text); cJSON_free(text); }
}
esp_err_t startOwnerInterface() {
    if (!controller) return ESP_OK;
    if (!createIdentity() || !createAccessWords()) return ESP_FAIL;
    browserSessionMutex=xSemaphoreCreateMutex();
    if(!browserSessionMutex)return ESP_ERR_NO_MEM;
    loadLocalTls();
    loadBrowserSessions();
    if(mdns_init()==ESP_OK) { mdns_hostname_set("gc-s3");mdns_instance_name_set("GC-S3");mdns_service_add("GC-S3 settings","_https","_tcp",443,nullptr,0); }
    for (unsigned index = 0; index < 2; ++index) {
        char* output = index ? setupAuthentication : authentication;
        const char* password = index ? accessWords.setup : accessWords.browser;
        char credential[72];
        std::snprintf(credential, sizeof(credential), "owner:%s", password);
        size_t encoded = 0;
        std::strcpy(output, "Basic ");
        if (mbedtls_base64_encode(reinterpret_cast<unsigned char*>(output + 6), sizeof(authentication) - 6, &encoded,
                                 reinterpret_cast<unsigned char*>(credential), std::strlen(credential)) != 0) return ESP_FAIL;
        output[6 + encoded] = 0;
        std::memset(credential, 0, sizeof(credential));
    }
    httpd_ssl_config_t config = HTTPD_SSL_CONFIG_DEFAULT();
    config.httpd.stack_size = 14336;
    config.httpd.max_open_sockets = 2;
    config.httpd.max_uri_handlers = 14;
    config.httpd.lru_purge_enable = true;
    config.servercert = reinterpret_cast<const uint8_t*>(ownerCertificate());
    config.servercert_len = std::strlen(ownerCertificate()) + 1;
    config.prvtkey_pem = reinterpret_cast<const uint8_t*>(identity.key);
    config.prvtkey_len = std::strlen(identity.key) + 1;
    esp_err_t error = httpd_ssl_start(&server, &config);
    if (error != ESP_OK) return error;
    httpd_uri_t home{};
    home.uri = "/"; home.method = HTTP_GET; home.handler = root;
    httpd_register_uri_handler(server, &home);
    httpd_uri_t information{};
    information.uri = "/api/status"; information.method = HTTP_GET; information.handler = status;
    httpd_register_uri_handler(server, &information);
    httpd_uri_t certificate{};
    certificate.uri="/api/certificate";certificate.method=HTTP_POST;certificate.handler=certificateChange;
    httpd_register_uri_handler(server,&certificate);
    httpd_uri_t ca{};
    ca.uri="/ca.crt";ca.method=HTTP_GET;ca.handler=caDownload;
    httpd_register_uri_handler(server,&ca);
    httpd_uri_t profile{};
    profile.uri="/iphone.mobileconfig";profile.method=HTTP_GET;profile.handler=iphoneProfile;
    httpd_register_uri_handler(server,&profile);
    for(const char* path : {"/api/session","/api/logout"}) {
        httpd_uri_t session{};
        session.uri=path;session.method=HTTP_POST;session.handler=browserLogin;
        httpd_register_uri_handler(server,&session);
    }
    for (const char* path : {"/api/wifi", "/api/permission", "/api/setup", "/api/reset-wifi", "/api/display"}) {
        httpd_uri_t endpoint{};
        endpoint.uri = path; endpoint.method = HTTP_POST; endpoint.handler = change;
        httpd_register_uri_handler(server, &endpoint);
    }
    ESP_LOGI("web", "Owner HTTPS interface ready");
    return ESP_OK;
}
void serviceOwnerInterface() {
    const uint32_t restart=certificateRestart;
    if(restart && static_cast<int32_t>(static_cast<uint32_t>(esp_timer_get_time()/1000)-restart)>=0) { forceMotorOff();esp_restart(); }
    if (server) serviceSetupHotspot(accessWords.hotspot);
}
} // namespace grind
