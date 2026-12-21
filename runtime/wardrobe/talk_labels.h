/* Include after wardrobe_links.h. EMF's text pool can be unavailable.
 * Read the local English table once at startup, before UI callbacks.
 * No game text is shipped, written to disk or sent to the log. */
#ifndef LV_TALK_LABELS_H
#define LV_TALK_LABELS_H
enum {
    /* Same stock En_Us block on both builds. Content patches can redirect the
     * active dictionary to a generated container with different offsets. */
    LV_TEXT_BYTES = 1753107,
    LV_TAGS = 17072, LV_TAG_STRIDE = 24, LV_TAG_END = 8 + LV_TAGS * LV_TAG_STRIDE
};
static uint8_t lv_text_block[LV_TEXT_BYTES];
static bool lv_text_ready;

static uint32_t lv_label_hash(const uint8_t *bytes,size_t n){
    uint32_t h=2166136261u;
    for(size_t i=0;i<n;i++)h=(h^bytes[i])*16777619u;
    return h;
}
static const uint8_t *lv_tag_at(size_t i){
    return lv_text_block+8+i*LV_TAG_STRIDE;
}
static bool lv_valid_text_block(void){
    /* Guard against an outdated container layout, then bound every relative
     * string reference independently. The sorted table supports binary search. */
    if(lv_label_hash(lv_text_block,sizeof lv_text_block)!=0xaae821c0u||
       lv_u32(lv_text_block)!=8||lv_u32(lv_text_block+4)!=LV_TAGS)return false;
    uint32_t prior=0;
    for(size_t i=0;i<LV_TAGS;i++){
        const uint8_t *row=lv_tag_at(i);
        uint32_t id=lv_u32(row);
        size_t start=8+i*LV_TAG_STRIDE+4+lv_u32(row+4);
        if((i&&id<=prior)||start<LV_TAG_END||start>LV_TEXT_BYTES||
           lv_u32(row+8)>LV_TEXT_BYTES-start)return false;
        prior=id;
    }
    return true;
}
static bool lv_read_english(const wchar_t *path,const SofEngineProfile *profile){
    LARGE_INTEGER offset,size;
    if(profile==&sof_1326332)offset.QuadPart=924868608;
    else if(profile==&sof_1317040)offset.QuadPart=921681920;
    else return false;
    HANDLE file=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
                            NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if(file==INVALID_HANDLE_VALUE)return false;
    DWORD got=0;
    bool ok=GetFileType(file)==FILE_TYPE_DISK&&GetFileSizeEx(file,&size)&&
            size.QuadPart>=offset.QuadPart+LV_TEXT_BYTES&&
            SetFilePointerEx(file,offset,NULL,FILE_BEGIN)&&
            ReadFile(file,lv_text_block,LV_TEXT_BYTES,&got,NULL)&&got==LV_TEXT_BYTES;
    CloseHandle(file);
    return ok&&lv_valid_text_block();
}
static void talk_labels_prepare(void){
    static bool attempted;
    if(attempted)return;
    attempted=true;
    EmfGameBuild build={.size=sizeof build};
    if(!lv_api||lv_api->size<offsetof(EmfApi,game_build)+sizeof lv_api->game_build||
       !lv_api->game_build||!lv_api->item_data||!lv_api->game_build(&build))return;
    const SofEngineProfile *profile=sof_engine_profile(&build);
    if(!profile)return;
    wchar_t path[SOF_WORLD_PATH];
    DWORD n=GetModuleFileNameW(NULL,path,SOF_WORLD_PATH);
    if(!n||n>=SOF_WORLD_PATH)return;
    wchar_t *tail=wcsrchr(path,L'\\');
    static const wchar_t suffix[]=L"\\enshrouded_054.dat";
    if(!tail||sizeof suffix/sizeof *suffix>SOF_WORLD_PATH-(size_t)(tail-path))return;
    memcpy(tail,suffix,sizeof suffix);
    lv_text_ready=lv_read_english(path,profile);
}
static bool lv_english_label(uint32_t key,char *out,size_t cap){
    size_t lo=0,hi=LV_TAGS;
    while(lo<hi){
        size_t mid=lo+(hi-lo)/2;
        const uint8_t *row=lv_tag_at(mid);
        uint32_t id=lv_u32(row);
        if(id<key){lo=mid+1;continue;}
        if(id>key){hi=mid;continue;}
        /* Length-delimited UTF-8. Omit the game's formatting tags and
         * collapse embedded whitespace for a single EMF clothing row. */
        const uint8_t *s=row+4+lv_u32(row+4);
        size_t length=lv_u32(row+8),used=0;
        if(!length||length>512)return false;
        bool tag=false,gap=false;
        for(size_t j=0;j<length;j++){
            uint8_t c=s[j];
            if(c=='<'){tag=true;continue;}
            if(tag){if(c=='>')tag=false;continue;}
            if(c==' '||c=='\t'||c=='\n'||c=='\r'){gap=used!=0;continue;}
            if(c<32||c==127||c=='>'||used+1+(size_t)gap>=cap)return false;
            if(gap)out[used++]=' ';
            gap=false;out[used++]=(char)c;
        }
        if(!used||tag||!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,out,(int)used,NULL,0))return false;
        out[used]=0;
        return true;
    }
    return false;
}
static void talk_label(EmfWorld *w,uint32_t item,char *label,size_t cap){
    if(!label||!cap)return;
    if(!item){snprintf(label,cap,"Original");return;}
    if(w&&lv_api&&lv_api->size>=offsetof(EmfApi,item_name)+sizeof lv_api->item_name&&lv_api->item_name){
        uint32_t n=lv_api->item_name(w,item,0,label,(uint32_t)cap);
        if(n&&n<cap&&label[0]){label[n]=0;return;}
    }
    if(w&&lv_text_ready&&lv_api&&lv_api->item_data){
        /* ItemInfo.name is a GUID in engine byte order. The game hashes the
         * 16 stored bytes directly to obtain the localization tag ID. */
        uint64_t size=0;
        const uint8_t *data=lv_api->item_data(w,item,&size);
        if(data&&size==2088&&lv_u32(data)==item&&
           lv_english_label(lv_label_hash(data+72,16),label,cap))return;
    }
    static const char *const generic[]={"Headwear","Upper garment","Gloves","Legwear","Footwear"};
    const char *fallback="Clothing";
    for(unsigned i=0;i<5;i++)if(lv_clothing(item,i)){fallback=generic[i];break;}
    snprintf(label,cap,"%s",fallback);
}
#endif
