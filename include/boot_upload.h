#pragma once
#include <WebServer.h>
#include <SD.h>
#include "startup.h"
#include "lvgl_manager.h"

namespace BootUpload {
static const char script[] PROGMEM = R"js(
(()=>{
 const el=id=>document.getElementById(id);
 const file=el('bootFile'), preview=el('bootPreview'), upload=el('bootUpload'), note=el('bootNote');
 const save=file.form.querySelector('button[type=submit]');
 let url;
 preview.onload=()=>preview.hidden=false;
 preview.onerror=()=>preview.hidden=true;
 preview.src='/settings/boot.jpg';
 file.onchange=()=>{
   if(url)URL.revokeObjectURL(url);
   upload.disabled=!file.files.length;
   preview.src=upload.disabled?'/settings/boot.jpg':(url=URL.createObjectURL(file.files[0]));
 };
 upload.onclick=async()=>{
   upload.disabled=file.disabled=save.disabled=true;
   note.textContent='Preparing boot image...';
   try {
     const image=await createImageBitmap(file.files[0]);
     const canvas=document.createElement('canvas');
     const scale=Math.min(1,960/Math.max(image.width,image.height));
     canvas.width=Math.max(1,Math.round(image.width*scale));
     canvas.height=Math.max(1,Math.round(image.height*scale));
     canvas.getContext('2d').drawImage(image,0,0,canvas.width,canvas.height);
     image.close();
     const jpg=await new Promise(resolve=>canvas.toBlob(resolve,'image/jpeg',0.94));
     if(!jpg)throw Error('Cannot prepare JPEG');
     const body=new FormData();
     body.append('boot',jpg,'boot.jpg');
     note.textContent='Uploading and preparing display cache...';
     const r=await fetch('/settings/boot.jpg?size='+jpg.size,{method:'POST',body});
     if(!r.ok)throw Error(await r.text());
     el('boot_photo').value='Folder';
     preview.src='/settings/boot.jpg?t='+Date.now();
     note.textContent='Uploaded. Choose Cache or Smart, then Save Settings & Reboot.';
   } catch(e) {note.textContent='Upload failed. '+e.message;}
   finally {upload.disabled=file.disabled=save.disabled=false;}
 };
})();
)js";

static void routes(WebServer *s) {
    static File part;
    static size_t expected;
    static bool success;
    static const char *path = "/boot/upload.part";
    s->on("/settings/boot.js", HTTP_GET, [s]() { s->send_P(200, "application/javascript", script); });
    s->on("/settings/boot.jpg", HTTP_GET, [s]() {
        s->sendHeader("Cache-Control", "no-store");
        if (!SD.exists("/boot/boot.jpg")) return s->send(404, "text/plain", "No boot image");
        File image = SD.open("/boot/boot.jpg");
        if (!image) return s->send(503, "text/plain", "SD unavailable");
        s->streamFile(image, "image/jpeg");
    });
    s->on("/settings/boot.jpg", HTTP_POST, [s]() {
        s->send(success ? 200 : 400, "text/plain", success ? "OK" : "Check JPEG and free SD space.");
        success = false;
    }, [s]() {
        auto &u = s->upload();
        if (u.status == UPLOAD_FILE_START) {
            success = false;
            expected = s->arg("size").toInt();
            if (u.name != "boot" || !expected || expected > 2097152) return;
            if (!SD.exists("/boot") && !SD.mkdir("/boot")) return;
            part = SD.open(path, FILE_WRITE);
        } else if (part && u.status == UPLOAD_FILE_WRITE) {
            if (u.totalSize + u.currentSize > expected || part.write(u.buf, u.currentSize) != u.currentSize) {
                part.close();
                SD.remove(path);
            }
        } else if (part && (u.status == UPLOAD_FILE_END || u.status == UPLOAD_FILE_ABORTED)) {
            part.close();
            success = u.status == UPLOAD_FILE_END && u.totalSize == expected &&
                      Startup::install(path, LVGLManager::getWidth(), LVGLManager::getHeight());
            if (!success) SD.remove(path);
        }
    });
}
}
