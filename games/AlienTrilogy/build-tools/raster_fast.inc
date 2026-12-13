        // MISTER-LINUX raster: the same triangles, depth test, texturing, lighting, fog and glow as the loop it stands
        // for (kept for Windows below), with the barycentric weights, 1/depth and the texture coordinates over depth
        // stepped along each row (they are linear on the screen) instead of divided out at every pixel: one divide a
        // pixel instead of about ten. The MiSTer's Cortex-A9 divides slowly. MiSTer port, WindyCityJess 2026-12-12.
        {const double fogStep=1.0/(12.*explorerFogScale);
        for(auto& polygon:polygons)if(!polygon.translucent)for(unsigned i=1;i+1<polygon.count;++i){
            auto a=polygon.points[0],b=polygon.points[i],c=polygon.points[i+1];for(auto point:{&a,&b,&c}){point->x/=depthScale;point->y/=depthScale;}double area=double(b.x-a.x)*(c.y-a.y)-double(b.y-a.y)*(c.x-a.x);if(std::abs(area)<.01)continue;
            int x0=std::clamp(std::min({a.x,b.x,c.x}),0L,LONG(depthWidth-1)),x1=std::clamp(std::max({a.x,b.x,c.x}),0L,LONG(depthWidth-1));
            int y0=std::clamp(std::min({a.y,b.y,c.y}),0L,LONG(depthHeight-1)),y1=std::clamp(std::max({a.y,b.y,c.y}),0L,LONG(depthHeight-1));
            const double inv=1/area,dux=(b.y-c.y)*inv,dvx=(c.y-a.y)*inv;
            const double i0=1/polygon.depths[0],i1=1/polygon.depths[i],i2=1/polygon.depths[i+1];
            const bool textured=polygon.texture!=nullptr,lit=polygon.nativeLighting,direct=polygon.directColor;
            double U0=0,U1=0,U2=0,V0=0,V1=0,V2=0;if(textured){U0=polygon.uv[0][0]*i0;U1=polygon.uv[i][0]*i1;U2=polygon.uv[i+1][0]*i2;V0=polygon.uv[0][1]*i0;V1=polygon.uv[i][1]*i1;V2=polygon.uv[i+1][1]*i2;}
            const auto& c0=polygon.colors[0];const auto& c1=polygon.colors[i];const auto& c2=polygon.colors[i+1];
            const unsigned flat=(unsigned(GetRValue(polygon.color))<<16)|(unsigned(GetGValue(polygon.color))<<8)|GetBValue(polygon.color);
            const unsigned flatR=GetRValue(polygon.color),flatG=GetGValue(polygon.color),flatB=GetBValue(polygon.color);
            for(int y=y0;y<=y1;++y){
                const double ur=(double(b.x-x0)*(c.y-y)-double(b.y-y)*(c.x-x0))*inv,vr=(double(c.x-x0)*(a.y-y)-double(c.y-y)*(a.x-x0))*inv;
                // the row's span: where u, v and w=1-u-v are all >= 0 (a pixel wider each side; the test below still decides)
                int lo=x0,hi=x1;bool empty=false;
                auto clip=[&](double f0,double d){if(d>0){double t=x0-f0/d;if(t>lo)lo=std::max(lo,int(std::floor(t))-1);}else if(d<0){double t=x0-f0/d;if(t<hi)hi=std::min(hi,int(std::floor(t))+1);}else if(f0<-1e-9)empty=true;};
                clip(ur,dux);clip(vr,dvx);clip(1-ur-vr,-dux-dvx);if(empty||lo>hi)continue;
                double u=ur+dux*(lo-x0),v=vr+dvx*(lo-x0);
                float* zrow=&depthBuffer[size_t(y)*depthWidth];unsigned* prow=&levelPixels[size_t(y)*depthWidth];
                for(int x=lo;x<=hi;++x,u+=dux,v+=dvx){const double w=1-u-v;
                    if(u<0||v<0||w<0)continue;const double reciprocal=u*i0+v*i1+w*i2;if(!(reciprocal>0))continue;
                    auto& z=zrow[x];if(!(reciprocal*z>1))continue;   // depth<z without the divide (both are positive)
                    const float depth=float(1/reciprocal);if(!(depth<z))continue;
                    unsigned color=flat;
                    if(direct){auto channel=[&](unsigned k){return unsigned(std::clamp(u*c0[k]+v*c1[k]+w*c2[k],0.,255.));};color=(channel(0)<<16)|(channel(1)<<8)|channel(2);}
                    if(textured){const double tx=(u*U0+v*U1+w*U2)*depth,ty=(u*V0+v*V1+w*V2)*depth;auto tex=(*polygon.texture)[std::clamp(int(ty),0,255)*256+std::clamp(int(tx),0,255)];if(!(tex>>24))continue;
                        unsigned lr=flatR,lg=flatG,lb=flatB;if(lit){lr=unsigned(std::clamp(u*c0[0]+v*c1[0]+w*c2[0],0.0,255.0));lg=unsigned(std::clamp(u*c0[1]+v*c1[1]+w*c2[1],0.0,255.0));lb=unsigned(std::clamp(u*c0[2]+v*c1[2]+w*c2[2],0.0,255.0));}
                        const unsigned r=std::min(255u,(((tex>>16)&255)*lr)>>7),g=std::min(255u,(((tex>>8)&255)*lg)>>7),bl=std::min(255u,((tex&255)*lb)>>7);color=(r<<16)|(g<<8)|bl;}
                    if(direct)++lastBulletTrailPixels;
                    if(polygon.fog){const unsigned f=255-unsigned(std::clamp(std::floor(depth*fogStep)-170.,0.,255.));color=(color&0xff000000)|(((((color>>16)&255)*f)>>8)<<16)|(((((color>>8)&255)*f)>>8)<<8)|(((color&255)*f)>>8);}
                    if(polygon.additive){auto previous=prow[x];auto r=std::min(255u,((previous>>16)&255)+((color>>16)&255)),g=std::min(255u,((previous>>8)&255)+((color>>8)&255)),bl=std::min(255u,(previous&255)+(color&255));prow[x]=(r<<16)|(g<<8)|bl;++lastFlamePixels;}
                    else{prow[x]=color;z=depth;}
                }
            }
        }}
