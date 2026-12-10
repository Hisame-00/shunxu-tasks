// File services and lazily decoded wallpaper. No external runtime.
// Read the license directly from embedded resources, without writing any files.
std::wstring licenseResource(int id){
    auto r=FindResourceW(instance,MAKEINTRESOURCEW(id),RT_RCDATA);
    if(!r)throw std::runtime_error("Missing license resource");
    auto data=static_cast<const char*>(LockResource(LoadResource(instance,r)));
    auto size=SizeofResource(instance,r);
    if(!data||!size)throw std::runtime_error("Empty license resource");
    auto raw=wide(std::string(data,size));std::wstring text;
    for(std::size_t i=0;i<raw.size();++i){
        if(raw[i]==L'\n'&&(i==0||raw[i-1]!=L'\r'))text+=L'\r';
        text+=raw[i];
    }
    return text;
}
std::wstring licenseText(){
    auto text=licenseResource(104)+L"\r\n\r\n"+licenseResource(103);
#ifdef __MINGW32__
    text+=L"\r\n\r\n"+licenseResource(107);
#endif
    return text;
}
INT_PTR CALLBACK licenseDialogProc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
    if(msg==WM_INITDIALOG){
        SetWindowTextW(w,tr(L"Shunxu-Tasks - License",L"Shunxu-Tasks - Лицензия"));
        SendDlgItemMessageW(w,1001,EM_SETLIMITTEXT,0x7ffffffe,0);
        SetDlgItemTextW(w,1001,reinterpret_cast<const wchar_t*>(lp));
        SendDlgItemMessageW(w,1001,EM_SETSEL,0,0);
        SetFocus(GetDlgItem(w,IDOK));return FALSE;
    }
    if(msg==WM_CLOSE||(msg==WM_COMMAND&&(LOWORD(wp)==IDOK||LOWORD(wp)==IDCANCEL))){EndDialog(w,0);return TRUE;}
    return FALSE;
}
void showLicense(HWND owner){
    auto text=licenseText();
    auto result=DialogBoxParamW(instance,MAKEINTRESOURCEW(105),owner,licenseDialogProc,reinterpret_cast<LPARAM>(text.c_str()));guardAfterPopup(owner);
    if(result==-1)throw std::runtime_error("License dialog initialization failed");
}
std::optional<std::filesystem::path> fileDialog(HWND owner,bool save,const wchar_t* filter,const wchar_t* extension,const std::filesystem::path& initial={},const wchar_t* suggested=L""){
    std::array<wchar_t,32768> buffer{};wcsncpy_s(buffer.data(),buffer.size(),suggested,_TRUNCATE);
    auto dir=initial.wstring();OPENFILENAMEW of{sizeof(of)};of.hwndOwner=owner;of.lpstrFilter=filter;of.lpstrFile=buffer.data();of.nMaxFile=DWORD(buffer.size());
    of.lpstrDefExt=extension;of.lpstrInitialDir=dir.empty()?nullptr:dir.c_str();of.Flags=OFN_EXPLORER|OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|(save?OFN_OVERWRITEPROMPT:OFN_FILEMUSTEXIST);
    BOOL selected=save?GetSaveFileNameW(&of):GetOpenFileNameW(&of);guardAfterPopup(owner);
    if(selected)return std::filesystem::path(buffer.data());return {};
}
ComPtr<IWICBitmapSource> decodeWallpaper(std::vector<unsigned char>& bytes,UINT maxWidth=1600,UINT maxHeight=1000){
    ComPtr<IWICImagingFactory> wic;require(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(wic.GetAddressOf())));
    ComPtr<IWICStream> stream;require(wic->CreateStream(stream.GetAddressOf()));require(stream->InitializeFromMemory(bytes.data(),DWORD(bytes.size())));
    ComPtr<IWICBitmapDecoder> decoder;require(wic->CreateDecoderFromStream(stream.Get(),nullptr,WICDecodeMetadataCacheOnDemand,decoder.GetAddressOf()));
    ComPtr<IWICBitmapFrameDecode> frame;require(decoder->GetFrame(0,frame.GetAddressOf()));UINT w=0,h=0;require(frame->GetSize(&w,&h));
    if(!w||!h||w>20000||h>20000||uint64_t(w)*h>100000000ull)throw std::runtime_error("Image exceeds limit");
    float factor=std::min({1.f,float(maxWidth)/w,float(maxHeight)/h});
    ComPtr<IWICBitmapScaler> scaler;require(wic->CreateBitmapScaler(scaler.GetAddressOf()));
    require(scaler->Initialize(frame.Get(),std::max(1u,UINT(w*factor)),std::max(1u,UINT(h*factor)),WICBitmapInterpolationModeFant));
    ComPtr<IWICFormatConverter> converter;require(wic->CreateFormatConverter(converter.GetAddressOf()));
    require(converter->Initialize(scaler.Get(),GUID_WICPixelFormat32bppPBGRA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom));
    ComPtr<IWICBitmap> bitmap;require(wic->CreateBitmapFromSource(converter.Get(),WICBitmapCacheOnLoad,bitmap.GetAddressOf()));
    ComPtr<IWICBitmapSource> result;require(bitmap.As(&result));return result;
}
// Small cached blur: downsample and two box-filter passes, once per image.
FrostImage makeFrost(IWICBitmapSource* source){
    UINT w=0,h=0;require(source->GetSize(&w,&h));
    float factor=std::min({1.f,96.f/w,96.f/h});
    FrostImage image{std::max(1u,UINT(w*factor)),std::max(1u,UINT(h*factor)),{}};
    ComPtr<IWICImagingFactory> wic;require(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(wic.GetAddressOf())));
    ComPtr<IWICBitmapScaler> scaler;require(wic->CreateBitmapScaler(scaler.GetAddressOf()));
    require(scaler->Initialize(source,image.width,image.height,WICBitmapInterpolationModeFant));
    UINT stride=image.width*4;image.pixels.resize(std::size_t(stride)*image.height);
    require(scaler->CopyPixels(nullptr,stride,UINT(image.pixels.size()),image.pixels.data()));
    auto temp=image.pixels;
    for(int pass=0;pass<2;++pass){
        for(UINT y=0;y<image.height;++y)for(UINT x=0;x<image.width;++x)for(UINT c=0;c<4;++c){
            unsigned sum=0;
            for(int j=-2;j<=2;++j)for(int i=-2;i<=2;++i){
                auto sx=std::clamp(int(x)+i,0,int(image.width)-1),sy=std::clamp(int(y)+j,0,int(image.height)-1);
                sum+=temp[(std::size_t(sy)*image.width+sx)*4+c];
            }
            image.pixels[(std::size_t(y)*image.width+x)*4+c]=BYTE(sum/25);
        }temp=image.pixels;
    }return image;
}
ComPtr<ID2D1Bitmap> frostBitmap(ID2D1RenderTarget* rt,const FrostImage& image){
    ComPtr<ID2D1Bitmap> bitmap;if(image.pixels.empty())return bitmap;
    auto properties=D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED),96,96);
    require(rt->CreateBitmap(D2D1::SizeU(image.width,image.height),image.pixels.data(),image.width*4,properties,bitmap.GetAddressOf()));return bitmap;
}
void clearWallpaper(View& v){v.wallpaperBitmap.Reset();v.frostBitmap.Reset();v.frostImage={};v.wallpaperAttempted=false;}
// Each render target owns its bitmap. Drop both caches on any shared background or theme change.
void invalidateWallpapers(){
    for(auto* v:{&mainView,&trayView}){
        clearWallpaper(*v);v->previewWallpaper=false;
        if(v->window)InvalidateRect(v->window,nullptr,FALSE);
    }
}
bool backgroundPreview(){return mainView.window&&mainView.page==Page::settings;}
bool visibleWallpaper(){return backgroundPreview()?mainView.draftWallpaper:wallpaperPresent;}
int visibleShade(){
    if(backgroundPreview())return light?mainView.draftLightShade:mainView.draftDarkShade;
    return light?lightShade:darkShade;
}
int visibleWallpaperX(){return backgroundPreview()?mainView.draftWallpaperX:wallpaperX;}
int visibleWallpaperY(){return backgroundPreview()?mainView.draftWallpaperY:wallpaperY;}
float wallpaperTextShadow(int shade){return .27f*std::clamp(1.f-shade/55.f,0.f,1.f);}
// Cover without stretching or exposing empty borders; move within the available crop.
D2D1_RECT_F wallpaperCrop(float iw,float ih,float w,float h,int offsetX,int offsetY){
    float zoom=std::max(w/iw,h/ih),cw=std::min(iw,w/zoom),ch=std::min(ih,h/zoom);
    float sx=(iw-cw)*(std::clamp(offsetX,-100,100)+100)/200.f;
    float sy=(ih-ch)*(std::clamp(offsetY,-100,100)+100)/200.f;
    return D2D1::RectF(sx,sy,sx+cw,sy+ch);
}
void repaintWallpaper(){
    for(auto* v:{&mainView,&trayView})if(v->window)InvalidateRect(v->window,nullptr,FALSE);
}
void drawWallpaper(View& v,Paint& p){
    const bool preview=backgroundPreview()&&mainView.wallpaperChanged;
    if(v.previewWallpaper!=preview){clearWallpaper(v);v.previewWallpaper=preview;}
    if(!visibleWallpaper())return;
    if(!v.wallpaperAttempted){
        v.wallpaperAttempted=true;
        try{
            std::vector<unsigned char> bytes;
            if(preview)bytes=mainView.newWallpaper;else {Store db(database);bytes=db.wallpaper();}
            if(!bytes.empty()){auto image=decodeWallpaper(bytes,v.popup?800u:1600u,v.popup?800u:1000u);
                require(v.target->CreateBitmapFromWicBitmap(image.Get(),nullptr,v.wallpaperBitmap.GetAddressOf()));
                v.frostImage=makeFrost(image.Get());v.frostBitmap=frostBitmap(p.rt,v.frostImage);}
        }catch(...){}
    }
    if(!v.wallpaperBitmap)return;
    auto size=logical(v),image=v.wallpaperBitmap->GetSize();float x=v.popup?0.f:58.f,w=size.width-x,h=size.height;
    if(w<=0||h<=0)return;
    auto source=wallpaperCrop(image.width,image.height,w,h,visibleWallpaperX(),visibleWallpaperY());
    auto dest=D2D1::RectF(x,0,size.width,size.height);
    p.rt->DrawBitmap(v.wallpaperBitmap.Get(),dest,1,D2D1_BITMAP_INTERPOLATION_MODE_LINEAR,source);
    float shade=visibleShade()/100.f;
    p.fill(dest,light?D2D1::ColorF(1,1,1,shade):D2D1::ColorF(0,0,0,shade));
    if(v.frostBitmap){
        auto bs=v.frostBitmap->GetSize();auto crop=wallpaperCrop(bs.width,bs.height,w,h,visibleWallpaperX(),visibleWallpaperY());
        float sx=w/std::max(.001f,crop.right-crop.left),sy=h/std::max(.001f,crop.bottom-crop.top);
        require(p.rt->CreateBitmapBrush(v.frostBitmap.Get(),D2D1::BitmapBrushProperties(D2D1_EXTEND_MODE_CLAMP,D2D1_EXTEND_MODE_CLAMP,D2D1_BITMAP_INTERPOLATION_MODE_LINEAR),D2D1::BrushProperties(),p.frostBrush.GetAddressOf()));
        p.frostBrush->SetTransform(D2D1::Matrix3x2F::Scale(sx,sy)*D2D1::Matrix3x2F::Translation(x-crop.left*sx,-crop.top*sy));
        p.frostBrush->SetOpacity(1-shade);
    }
}
// Popup glass uses the owner's existing blurred photo, not desktop capture.
FrostImage popupFrost(HWND owner){
    if(owner==trayView.window)return trayView.frostImage;
    if(owner==mainView.window||owner==editor)return mainView.frostImage;
    return {};
}
void paintPopupGlass(Paint& p,ComPtr<ID2D1Bitmap>& bitmap,const FrostImage& image,float width,float height){
    if(width<=0||height<=0)return;
    auto r=D2D1::RectF(0,0,width,height);
    if(!bitmap&&!image.pixels.empty())bitmap=frostBitmap(p.rt,image);
    if(bitmap){
        auto sz=bitmap->GetSize();auto crop=wallpaperCrop(sz.width,sz.height,width,height,visibleWallpaperX(),visibleWallpaperY());
        p.rt->DrawBitmap(bitmap.Get(),r,1,D2D1_BITMAP_INTERPOLATION_MODE_LINEAR,crop);
        p.fill(r,light?D2D1::ColorF(.98f,.98f,.98f,.40f):D2D1::ColorF(.086f,.086f,.086f,.38f));
    }else{
        ComPtr<ID2D1GradientStopCollection> stops;ComPtr<ID2D1LinearGradientBrush> brush;
        D2D1_GRADIENT_STOP colors[]={{0,color(0x30363c,0xffffff)},{1,color(0x1d2024,0xe6e8e9)}};
        require(p.rt->CreateGradientStopCollection(colors,2,stops.GetAddressOf()));
        require(p.rt->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(0,0),D2D1::Point2F(width,height)),stops.Get(),brush.GetAddressOf()));
        p.rt->FillRectangle(r,brush.Get());
    }
    p.border(D2D1::RectF(.5f,.5f,width-.5f,height-.5f),light?D2D1::ColorF(.3f,.3f,.3f,.26f):D2D1::ColorF(1,1,1,.23f),7);
}
void changeStartup(bool on){
    HKEY key{};if(RegCreateKeyExW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Run",0,nullptr,0,KEY_SET_VALUE,nullptr,&key,nullptr)!=ERROR_SUCCESS)throw std::runtime_error("Startup registry unavailable");
    LSTATUS result=ERROR_SUCCESS;
    // Only change this application's per-user startup registration.
    if(on){auto value=L"\""+(home/L"Shunxu-Tasks.exe").wstring()+L"\" --tray";result=RegSetValueExW(key,L"Shunxu-Tasks-Native",0,REG_SZ,reinterpret_cast<const BYTE*>(value.c_str()),DWORD((value.size()+1)*sizeof(wchar_t)));}
    else{result=RegDeleteValueW(key,L"Shunxu-Tasks-Native");if(result==ERROR_FILE_NOT_FOUND)result=ERROR_SUCCESS;}
    RegCloseKey(key);if(result!=ERROR_SUCCESS)throw std::runtime_error("Startup setting failed");
}
void saveGeometry(View& v){
    if(!v.window||v.popup)return;
    WINDOWPLACEMENT wp{sizeof(wp)};if(!GetWindowPlacement(v.window,&wp))return;
    auto r=wp.rcNormalPosition;
    try{Store db(database);db.preference("geometry",std::to_string(r.left)+","+std::to_string(r.top)+","+std::to_string(r.right-r.left)+","+std::to_string(r.bottom-r.top));db.preference("maximized",wp.showCmd==SW_SHOWMAXIMIZED?"true":"false");}catch(...){}
}
void restoreGeometry(int& x,int& y,int& w,int& h,const RECT& work){
    try{Store db(database);auto value=db.preference("geometry");int xx,yy,ww,hh;
        if(value&&sscanf_s(value->c_str(),"%d,%d,%d,%d",&xx,&yy,&ww,&hh)==4&&ww>=520&&hh>=400&&ww<=10000&&hh<=10000){
            w=std::min(ww,int(work.right-work.left));h=std::min(hh,int(work.bottom-work.top));
            x=std::clamp(xx,int(work.left),std::max(int(work.left),int(work.right)-w));y=std::clamp(yy,int(work.top),std::max(int(work.top),int(work.bottom)-h));
        }
    }catch(...){}
}
void chooseWallpaper(View& v){
    auto file=fileDialog(v.window,false,L"Images (*.png;*.jpg;*.jpeg)\0*.png;*.jpg;*.jpeg\0\0",nullptr,lastFolder);
    if(!file)return;auto n=std::filesystem::file_size(*file);if(!n||n>32*1024*1024)throw std::runtime_error("Image exceeds limit");
    std::ifstream in(*file,std::ios::binary);if(!in)throw std::runtime_error("Cannot read image");
    std::vector<unsigned char> bytes(static_cast<std::size_t>(n));if(!in.read(reinterpret_cast<char*>(bytes.data()),std::streamsize(n)))throw std::runtime_error("Cannot read image");
    decodeWallpaper(bytes);v.newWallpaper=std::move(bytes);v.draftWallpaper=true;v.wallpaperChanged=true;lastFolder=file->parent_path();invalidateWallpapers();
    {Store db(database);db.preference("wallpaperFolder",utf8(lastFolder.wstring()));}
}
void saveBackup(View& v){
    auto folder=home/L"backups";std::filesystem::create_directories(folder);
    auto name=L"Shunxu-Tasks-"+wide(date_string(today()))+L".sqlite3";
    auto file=fileDialog(v.window,true,L"Native backup (*.sqlite3)\0*.sqlite3\0\0",L"sqlite3",folder,name.c_str());
    if(!file)return;Store db(database);db.backup(*file);
    info(v.window,tr(L"Backup saved.",L"Резервная копия сохранена."));
}
void openBackups(View& v){
    auto folder=home/L"backups";std::filesystem::create_directories(folder);ShellExecuteW(v.window,L"open",folder.c_str(),nullptr,nullptr,SW_SHOWNORMAL);
}
void readSettings(){
    Store db(database);loadTimeZones();timeZoneKey=wide(db.preference("timeZone").value_or(""));ru=db.preference("language")=="ru";light=db.preference("theme")=="LIGHT";closeToTray=db.preference("closeToTray")!="false";
    autostart=db.preference("autostart")=="true";wallpaperPresent=db.hasWallpaper();firstWeekday=0;
    auto shade=[&](const char* key,int fallback){try{auto value=db.preference(key);return value?std::clamp(std::stoi(*value),0,100):fallback;}catch(...){return fallback;}};
    darkShade=shade("wallpaperShadeDark",30);lightShade=shade("wallpaperShadeLight",25);
    auto position=[&](const char* key){try{auto value=db.preference(key);return value?std::clamp(std::stoi(*value),-100,100):0;}catch(...){return 0;}};
    wallpaperX=position("wallpaperX");wallpaperY=position("wallpaperY");
    lastFolder=wide(db.preference("wallpaperFolder").value_or(""));
    invalidateWallpapers();
    if(auto week=db.preference("firstWeekday");week&&week->size()==1&&(*week)[0]>='0'&&(*week)[0]<='6')firstWeekday=(*week)[0]-'0';
}
void resetPreferences(){
    Store db(database);db.preference("theme","DARK");db.preference("language","en");db.preference("closeToTray","true");
    db.preference("timeZone","");db.preference("firstWeekday","0");db.preference("autostart","false");db.preference("wallpaperFolder","");db.preference("wallpaperShadeDark","30");db.preference("wallpaperShadeLight","25");db.preference("wallpaperX","0");db.preference("wallpaperY","0");db.wallpaper({});
}
void applyWindowBrand(HWND w);
void restoreBackup(View& v){
    auto file=fileDialog(v.window,false,L"Native backup (*.sqlite3)\0*.sqlite3\0\0",L"sqlite3",home/L"backups");
    if(!file)return;if(std::filesystem::equivalent(*file,database))return;
    if(!confirm(v.window,tr(L"Replace all current native data with this backup?",L"Заменить все текущие данные нативной версии этой копией?")))return;
    auto folder=home/L"backups";std::filesystem::create_directories(folder);
    auto stamp=std::chrono::system_clock::now().time_since_epoch().count();
    auto safety=folder/(L"before-restore-"+wide(std::to_string(stamp))+L".sqlite3");
    {Store db(database);db.backup(safety);db.restore(*file);}
    readSettings();if(auto current=mainView.window)applyWindowBrand(current);if(trayView.window)applyWindowBrand(trayView.window);
    refresh();navigate(v,Page::settings);
    changeStartup(autostart);
}

int initialShow(){
    try{Store db(database);if(db.preference("maximized")=="true")return SW_MAXIMIZE;}catch(...){}
    return SW_SHOW;
}
HICON makeTrayGlyph(){
    DWORD value=0,size=sizeof(value);
    bool darkIcon=RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",L"SystemUsesLightTheme",RRF_RT_REG_DWORD,nullptr,&value,&size)==ERROR_SUCCESS&&value==1;
    std::array<BYTE,32> mask{},pixels{};mask.fill(0xff);
    auto dot=[&](int x,int y){BYTE bit=BYTE(0x80u>>(x%8));int i=y*2+x/8;mask[i]&=BYTE(~bit);if(!darkIcon)pixels[i]|=bit;};
    for(int y:{3,8,13}){dot(1,y);dot(2,y+1);dot(3,y);dot(4,y-1);dot(5,y-2);for(int x=8;x<15;++x)dot(x,y);}
    return CreateIcon(instance,16,16,1,1,mask.data(),pixels.data());
}
// A stable, version-independent identity for each portable data directory.
// Hash locally; no machine identifier, persistent registry entry or network access.
std::wstring portableTaskbarId(std::wstring folder){
    int n=LCMapStringEx(LOCALE_NAME_INVARIANT,LCMAP_LOWERCASE,folder.data(),int(folder.size()),nullptr,0,nullptr,nullptr,0);
    if(n>0){std::wstring lower(std::size_t(n),L'\0');if(LCMapStringEx(LOCALE_NAME_INVARIANT,LCMAP_LOWERCASE,folder.data(),int(folder.size()),lower.data(),n,nullptr,nullptr,0)>0)folder=std::move(lower);}
    uint64_t hash=14695981039346656037ull;
    for(wchar_t c:folder){hash^=uint64_t(c);hash*=1099511628211ull;}
    wchar_t suffix[17]{};swprintf_s(suffix,17,L"%016llx",static_cast<unsigned long long>(hash));
    return std::wstring(L"Hisame00.ShunxuTasks.Portable.")+suffix;
}
std::wstring modulePath(){
    std::wstring path(32768,L'\0');DWORD n=GetModuleFileNameW(nullptr,path.data(),DWORD(path.size()));
    if(!n||n>=path.size())throw std::runtime_error("Cannot find executable");
    path.resize(n);return path;
}
HRESULT setShellString(IPropertyStore* store,REFPROPERTYKEY key,const std::wstring& text){
    PROPVARIANT value{};auto hr=InitPropVariantFromString(text.c_str(),&value);
    if(SUCCEEDED(hr))hr=store->SetValue(key,value);
    PropVariantClear(&value);return hr;
}
bool applyTaskbarIdentity(HWND w){
    if(executablePath.empty()||taskbarId.empty())return false;
    ComPtr<IPropertyStore> store;
    if(FAILED(SHGetPropertyStoreForWindow(w,IID_PPV_ARGS(store.GetAddressOf()))))return false;
    // Set relaunch properties before AppUserModelID, which triggers the shell refresh.
    if(FAILED(setShellString(store.Get(),PKEY_AppUserModel_RelaunchCommand,L"\""+executablePath+L"\"")))return false;
    if(FAILED(setShellString(store.Get(),PKEY_AppUserModel_RelaunchDisplayNameResource,L"@"+executablePath+L",-106")))return false;
    if(FAILED(setShellString(store.Get(),PKEY_AppUserModel_RelaunchIconResource,executablePath+L",-1")))return false;
    return SUCCEEDED(setShellString(store.Get(),PKEY_AppUserModel_ID,taskbarId));
}
void clearTaskbarIdentity(HWND w){
    ComPtr<IPropertyStore> store;
    if(FAILED(SHGetPropertyStoreForWindow(w,IID_PPV_ARGS(store.GetAddressOf()))))return;
    PROPVARIANT empty{};
    for(auto key:{PKEY_AppUserModel_RelaunchCommand,PKEY_AppUserModel_RelaunchDisplayNameResource,PKEY_AppUserModel_RelaunchIconResource,PKEY_AppUserModel_ID})
        store->SetValue(key,empty);
}
// Use the same embedded multi-resolution ICO for both application themes.
void applyWindowBrand(HWND w){
    int dark=light?0:1;DwmSetWindowAttribute(w,20,&dark,sizeof(dark));
    if(!brandLarge)brandLarge=static_cast<HICON>(LoadImageW(instance,MAKEINTRESOURCEW(1),IMAGE_ICON,
        GetSystemMetrics(SM_CXICON),GetSystemMetrics(SM_CYICON),0));
    if(!brandSmall)brandSmall=static_cast<HICON>(LoadImageW(instance,MAKEINTRESOURCEW(1),IMAGE_ICON,
        GetSystemMetrics(SM_CXSMICON),GetSystemMetrics(SM_CYSMICON),0));
    if(brandSmall)SendMessageW(w,WM_SETICON,ICON_SMALL,reinterpret_cast<LPARAM>(brandSmall));
    if(brandLarge)SendMessageW(w,WM_SETICON,ICON_BIG,reinterpret_cast<LPARAM>(brandLarge));
}
void releaseBrand(){
    if(brandLarge){DestroyIcon(brandLarge);brandLarge=nullptr;}
    if(brandSmall){DestroyIcon(brandSmall);brandSmall=nullptr;}
}
