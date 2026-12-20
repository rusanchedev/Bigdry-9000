import sys, math
from PIL import Image
base=sys.argv[1]
im=Image.open(base+"/logo_rusanche.png").convert("RGB"); W,H=im.size
RUNS=[(17,70),(93,102),(105,119),(123,136),(138,154),(156,171),(174,189),(192,207),(210,225),(228,233),(236,251),(254,269),(273,294)]
CHIP_X0=3; CHIP_W=81          # recorte simétrico alrededor del centro del chip (43,5)
def v565(r,g,b): return ((r&0xF8)<<8)|((g&0xFC)<<3)|(b>>3)
def volcar(nombre,img):
    d=[]
    for y in range(img.height):
        for x in range(img.width):
            v=v565(*img.getpixel((x,y))); d+=[v&0xFF,v>>8]
    l=["    "+",".join(f"0x{b:02x}" for b in d[i:i+24])+"," for i in range(0,len(d),24)]
    return (f"static const uint8_t {nombre}_map[] = {{\n"+"\n".join(l)+"\n};\n"
            f"const lv_img_dsc_t {nombre} = {{ .header.cf = LV_IMG_CF_TRUE_COLOR, .header.w = {img.width}, .header.h = {img.height},\n"
            f"    .data_size = sizeof({nombre}_map), .data = {nombre}_map }};\n\n")
src='/* Piezas del logo rusanche.com para la animación de reposo. GENERADO por scripts/piezas.py; no editar a mano. */\n#include "lvgl.h"\n#include "logo_piezas.h"\n\n'
lets=[]
for i,(a,b) in enumerate(RUNS[1:],1):
    prev=RUNS[i-1][1]; ultimo=(i+1==len(RUNS))
    x0=(prev+a)//2+1; x1=W-1 if ultimo else (b+RUNS[i+1][0])//2
    lets.append(x0); src+=volcar(f"logo_letra{i-1}",im.crop((x0,0,x1+1,H)))
chip=im.crop((CHIP_X0,0,CHIP_X0+CHIP_W,H)); N=12
for k in range(N):
    c=max(math.cos(math.radians(90*k/N)),0.04); nw=max(2,round(CHIP_W*c))
    lienzo=Image.new("RGB",(CHIP_W,H),(0x0b,0x10,0x16)); lienzo.paste(chip.resize((nw,H),Image.LANCZOS),((CHIP_W-nw)//2,0))
    src+=volcar(f"logo_chip{k}",lienzo)
src+="const lv_img_dsc_t *const LOGO_CHIP[LOGO_CHIP_N] = {"+",".join(f"&logo_chip{k}" for k in range(N))+"};\n"
src+="const lv_img_dsc_t *const LOGO_LETRA[LOGO_LETRAS_N] = {"+",".join(f"&logo_letra{k}" for k in range(12))+"};\n"
src+="const int16_t LOGO_LETRA_X[LOGO_LETRAS_N] = {"+",".join(map(str,lets))+"};\n"
open(sys.argv[2]+"/logo_piezas.c","w").write(src)
open(sys.argv[2]+"/logo_piezas.h","w").write(f'''/* Piezas del logo 325x81: chip y 12 letras sueltas. */
#pragma once
#include "lvgl.h"
#define LOGO_W 325
#define LOGO_H 81
#define LOGO_CHIP_X {CHIP_X0}
#define LOGO_CHIP_W {CHIP_W}
#define LOGO_CHIP_N {N}
#define LOGO_LETRAS_N 12
extern const lv_img_dsc_t *const LOGO_CHIP[LOGO_CHIP_N];     /* media vuelta: 0 (de frente) a casi 90 grados (de canto) */
extern const lv_img_dsc_t *const LOGO_LETRA[LOGO_LETRAS_N];
extern const int16_t LOGO_LETRA_X[LOGO_LETRAS_N];            /* x de cada letra dentro del logo */
''')
print("ok",lets)
