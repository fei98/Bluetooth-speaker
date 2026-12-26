#pragma once
// Included inside the music namespace in both renderers.
static uint8_t rowBits[42][128];
struct LineLayout{
    uint16_t glyph[42];
    uint8_t widths[42];
    int count=0,width=0;
    void set(const char *&s,int size,bool ellipsis,int maximum=456){
        while(*s && count<42){
            const char *prev=s;
            unsigned code=next(s);
            int w=code<128?size/2:size;
            if(width+w>maximum){
                s=prev;
                if(ellipsis){
                    while(count && width+size>maximum)width-=widths[--count];
                    glyph[count]=findGlyph(0x2026);
                    widths[count++]=size;
                    width+=size;
                }
                break;
            }
            widths[count]=w;
            width+=w;
            glyph[count++]=findGlyph(code);
        }
    }
};
