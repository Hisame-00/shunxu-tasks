// Native Markdown layout: measure and paint through the same DirectWrite layouts.
namespace md=shunxu::markdown;
ComPtr<IDWriteTextLayout> styledLayout(const std::wstring& source,IDWriteTextFormat* format,float width){
    auto text=md::inlineText(source);ComPtr<IDWriteTextLayout> layout;
    require(writing->CreateTextLayout(text.text.data(),UINT32(text.text.size()),format,std::max(1.f,width),100000.f,layout.GetAddressOf()));
    for(auto& span:text.spans){DWRITE_TEXT_RANGE r{UINT32(span.start),UINT32(span.length)};
        if(span.flags&md::bold)require(layout->SetFontWeight(DWRITE_FONT_WEIGHT_BOLD,r));
        if(span.flags&md::italic)require(layout->SetFontStyle(DWRITE_FONT_STYLE_ITALIC,r));
        if(span.flags&md::strike)require(layout->SetStrikethrough(TRUE,r));
        if(span.flags&md::code)require(layout->SetFontFamilyName(L"Consolas",r));
    }return layout;
}
float layoutHeight(IDWriteTextLayout* layout){DWRITE_TEXT_METRICS m{};require(layout->GetMetrics(&m));return std::ceil(m.height);}
float descriptionLayout(const std::string& source,float width,Paint* paint=nullptr,View* view=nullptr,
                        const Occurrence* occurrence=nullptr,float x=0,float y=0,D2D1_COLOR_F ink=D2D1::ColorF(0)){
    if(source.empty())return 0;
    width=std::max(1.f,width);float start=y;auto format=wrapFormat(13),headingFormat=wrapFormat(14,true),headerFormat=wrapFormat(13,true);
    auto blocks=md::parse(wide(source));
    for(std::size_t i=0;i<blocks.size();++i){
        auto& block=blocks[i];
        if(block.kind==md::Kind::blank){y+=7;continue;}
        if(block.kind!=md::Kind::table){
            auto layout=styledLayout(block.text,block.kind==md::Kind::heading?headingFormat.Get():format.Get(),width);
            if(paint)paint->wrapped(layout.Get(),x,y,ink);
            y+=layoutHeight(layout.Get())+2;continue;
        }
        auto count=block.cells.front().size();if(!count)continue;
        // Fit columns proportionally to their content; retain a readable minimum width.
        float total=std::max(width,float(count)*72.f),extra=total-float(count)*72.f;
        std::vector<float> widths(count,72.f),weights(count,1.f);float sum=0;
        for(std::size_t c=0;c<count;++c){
            for(auto& row:block.cells)weights[c]=std::max(weights[c],float(std::min<std::size_t>(row[c].size(),60)));
            sum+=weights[c];
        }
        for(std::size_t c=0;c<count;++c)widths[c]+=extra*weights[c]/sum;
        float offset=0,overflow=std::max(0.f,total-width);
        std::tuple<std::int64_t,Date,std::size_t> key{};
        if(paint&&view&&occurrence&&overflow>1){key={occurrence->event.id,occurrence->date,i};offset=std::clamp(view->tableOffsets[key],0.f,overflow);}
        float tableTop=y;
        for(std::size_t r=0;r<block.cells.size();++r){
            std::vector<ComPtr<IDWriteTextLayout>> layouts;layouts.reserve(count);float height=26;
            for(std::size_t c=0;c<count;++c){
                auto layout=styledLayout(block.cells[r][c],r==0?headerFormat.Get():format.Get(),widths[c]-12);
                height=std::max(height,layoutHeight(layout.Get())+10);layouts.push_back(std::move(layout));
            }
            if(paint){
                paint->rt->PushAxisAlignedClip(D2D1::RectF(x,y,x+width,y+height),D2D1_ANTIALIAS_MODE_ALIASED);
                float left=x-offset;
                for(std::size_t c=0;c<count;++c){
                    auto cell=D2D1::RectF(left,y,left+widths[c],y+height);
                    if(r==0)paint->fill(cell,view&&view->wallpaperBitmap?glassSelection():surface());
                    paint->border(cell,view&&view->wallpaperBitmap?glassEdge():lineColor(),0);
                    paint->wrapped(layouts[c].Get(),left+6,y+5,ink);left+=widths[c];
                }
                paint->rt->PopAxisAlignedClip();
            }y+=height;
        }
        if(overflow>1){
            if(paint&&view&&occurrence){
                auto track=D2D1::RectF(x,y+3,x+width,y+19);
                paint->fill(track,lineColor(),3);float thumb=std::max(16.f,width*width/total),travel=std::max(0.f,width-thumb);
                paint->fill(D2D1::RectF(x+travel*offset/overflow,y+5,x+travel*offset/overflow+thumb,y+17),accent(),3);
                // Clicking either half of the track pages the table horizontally.
                auto l=track,r=track;l.right=r.left=x+width/2;
                hit(*view,l,[view,key,width,overflow]{view->tableOffsets[key]=std::max(0.f,view->tableOffsets[key]-width*.8f);});
                hit(*view,r,[view,key,width,overflow]{view->tableOffsets[key]=std::min(overflow,view->tableOffsets[key]+width*.8f);});
            }y+=22;
        }
        (void)tableTop;y+=4;
    }return y-start;
}
