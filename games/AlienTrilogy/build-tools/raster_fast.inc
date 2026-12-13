        // MISTER-LINUX raster: the same triangles, depth test, texturing, lighting, fog and glow as the loop it stands
        // for (kept for Windows below), with the barycentric weights, 1/depth and the texture coordinates over depth
        // stepped along each row (they are linear on the screen) instead of divided out at every pixel: one divide a
        // pixel instead of about ten. The MiSTer's Cortex-A9 divides slowly. MiSTer port, WindyCityJess 2026-12-12.
        {static double rasterSum=0;static unsigned rasterN=0;const double rasterStart=renderClock();
        auto fbits=[](float f){std::int32_t i;std::memcpy(&i,&f,4);return i;};
        auto byteOf=[](float f){const int i=int(f);return unsigned(i<0?0:i>255?255:i);};   // as unsigned(std::clamp(f,0,255))
        const float fogStep=float(1.0/(12.*explorerFogScale));
        for(auto& polygon:polygons)if(!polygon.translucent)for(unsigned i=1;i+1<polygon.count;++i){
            auto a=polygon.points[0],b=polygon.points[i],c=polygon.points[i+1];for(auto point:{&a,&b,&c}){point->x/=depthScale;point->y/=depthScale;}double area=double(b.x-a.x)*(c.y-a.y)-double(b.y-a.y)*(c.x-a.x);if(std::abs(area)<.01)continue;
            int x0=std::clamp(std::min({a.x,b.x,c.x}),0L,LONG(depthWidth-1)),x1=std::clamp(std::max({a.x,b.x,c.x}),0L,LONG(depthWidth-1));
            int y0=std::clamp(std::min({a.y,b.y,c.y}),0L,LONG(depthHeight-1)),y1=std::clamp(std::max({a.y,b.y,c.y}),0L,LONG(depthHeight-1));
            const float inv=float(1/area),dux=float((b.y-c.y)/area),dvx=float((c.y-a.y)/area);
            const float i0=float(1/polygon.depths[0]),i1=float(1/polygon.depths[i]),i2=float(1/polygon.depths[i+1]);
            const bool textured=polygon.texture!=nullptr,lit=polygon.nativeLighting,direct=polygon.directColor;
            float U0=0,U1=0,U2=0,V0=0,V1=0,V2=0;if(textured){U0=polygon.uv[0][0]*i0;U1=polygon.uv[i][0]*i1;U2=polygon.uv[i+1][0]*i2;V0=polygon.uv[0][1]*i0;V1=polygon.uv[i][1]*i1;V2=polygon.uv[i+1][1]*i2;}
            const auto& c0=polygon.colors[0];const auto& c1=polygon.colors[i];const auto& c2=polygon.colors[i+1];
            const unsigned flat=(unsigned(GetRValue(polygon.color))<<16)|(unsigned(GetGValue(polygon.color))<<8)|GetBValue(polygon.color);
            const unsigned flatR=GetRValue(polygon.color),flatG=GetGValue(polygon.color),flatB=GetBValue(polygon.color);
            for(int y=y0;y<=y1;++y){
                const float ur=float((double(b.x-x0)*(c.y-y)-double(b.y-y)*(c.x-x0))/area),vr=float((double(c.x-x0)*(a.y-y)-double(c.y-y)*(a.x-x0))/area);
                // the row's span: where u, v and w=1-u-v are all >= 0 (a pixel wider each side; the test below still decides)
                int lo=x0,hi=x1;bool empty=false;
                auto clip=[&](float f0,float d){if(d>0){float t=x0-f0/d;if(t>lo)lo=std::max(lo,int(std::floor(t))-1);}else if(d<0){float t=x0-f0/d;if(t<hi)hi=std::min(hi,int(std::floor(t))+1);}else if(f0<-1e-9)empty=true;};
                clip(ur,dux);clip(vr,dvx);clip(1-ur-vr,-dux-dvx);if(empty||lo>hi)continue;
                float u=ur+dux*(lo-x0),v=vr+dvx*(lo-x0);
                float* zrow=&depthBuffer[size_t(y)*depthWidth];unsigned* prow=&levelPixels[size_t(y)*depthWidth];
                // The tests below compare the floats' bit patterns as integers (positive floats order as their bits, and
                // a negative one has the sign bit set): on the Cortex-A9 every float compare stalls the pipeline.
                for(int x=lo;x<=hi;++x,u+=dux,v+=dvx){const float w=1-u-v;
                    if((fbits(u)|fbits(v)|fbits(w))<0)continue;const float reciprocal=u*i0+v*i1+w*i2;if(fbits(reciprocal)<=0)continue;
                    auto& z=zrow[x];if(fbits(reciprocal*z)<=0x3f800000)continue;   // depth<z without the divide (both are positive)
                    const float depth=1/reciprocal;if(fbits(depth)>=fbits(z))continue;
                    unsigned color=flat;
                    if(direct){auto channel=[&](unsigned k){return byteOf(u*float(c0[k])+v*float(c1[k])+w*float(c2[k]));};color=(channel(0)<<16)|(channel(1)<<8)|channel(2);}
                    if(textured){const float tx=(u*U0+v*U1+w*U2)*depth,ty=(u*V0+v*V1+w*V2)*depth;auto tex=(*polygon.texture)[std::clamp(int(ty),0,255)*256+std::clamp(int(tx),0,255)];if(!(tex>>24))continue;
                        unsigned lr=flatR,lg=flatG,lb=flatB;if(lit){lr=byteOf(u*float(c0[0])+v*float(c1[0])+w*float(c2[0]));lg=byteOf(u*float(c0[1])+v*float(c1[1])+w*float(c2[1]));lb=byteOf(u*float(c0[2])+v*float(c1[2])+w*float(c2[2]));}
                        const unsigned r=std::min(255u,(((tex>>16)&255)*lr)>>7),g=std::min(255u,(((tex>>8)&255)*lg)>>7),bl=std::min(255u,((tex&255)*lb)>>7);color=(r<<16)|(g<<8)|bl;}
                    if(direct)++lastBulletTrailPixels;
                    if(polygon.fog){const unsigned f=255-byteOf(float(int(depth*fogStep)-170));color=(color&0xff000000)|(((((color>>16)&255)*f)>>8)<<16)|(((((color>>8)&255)*f)>>8)<<8)|(((color&255)*f)>>8);}
                    if(polygon.additive){auto previous=prow[x];auto r=std::min(255u,((previous>>16)&255)+((color>>16)&255)),g=std::min(255u,((previous>>8)&255)+((color>>8)&255)),bl=std::min(255u,(previous&255)+(color&255));prow[x]=(r<<16)|(g<<8)|bl;++lastFlamePixels;}
                    else{prow[x]=color;z=depth;}
                }
            }
        }
        rasterSum+=renderClock()-rasterStart;if(++rasterN==300){static const bool on=getenv("AT_STAGES")!=nullptr;if(on)fprintf(stderr,"at: raster loop ms %.1f\n",rasterSum/300);rasterSum=0;rasterN=0;}}
