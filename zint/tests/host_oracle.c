#include <stdio.h>
#include <string.h>
#include "zint.h"
int main(void) {
    const unsigned char data[]="dunit local test 123";
    const int codes[]={BARCODE_CODE128,BARCODE_QRCODE};
    for(int k=0;k<2;k++){
        struct zint_symbol *s=ZBarcode_Create();
        if(!s)return 1;
        s->symbology=codes[k];
        int rc=ZBarcode_Encode(s,data,(int)strlen((const char *)data));
        if(rc>=ZINT_ERROR){fprintf(stderr,"%s\n",s->errtxt);return 2;}
        printf("%d %d %d\n",codes[k],s->width,s->rows);
        for(int y=0;y<s->rows;y++){
            for(int x=0;x<s->width;x++)putchar(((s->encoded_data[y][x>>3]>>(x&7))&1)?'1':'0');
            putchar('\n');
        }
        ZBarcode_Delete(s);
    }
    return 0;
}
