    // Grove pieces live on the same measured crown and spine as the old
    // sets. Avoid the ear joints: the hat should stay put through a flick.
    void petals(V3 at, RGB hue, RGB center, double scale, int n=7) {
        for (int i=0;i<n;i++) {
            const double angle=circle*i/n;
            const V3 offset{std::sin(angle)*.116, -.003*(i%2), std::cos(angle)*.116};
            oval(skull,hue,at+offset*scale,V3{.071,.04,.099}*scale,360.*i/n,1,12);
        }
        oval(skull,center,at+V3{0,-.043*scale,0},V3{.084,.039,.084}*scale);
    }
    void badge(V3 at, RGB edge, RGB center, double r=.093) {
        oval(skull,edge,at,{r,.026,r});
        oval(skull,center,at+V3{0,-.022,0},{r*.775,.019,r*.775});
    }
    void visor(RGB crown, RGB edge) {
        const auto h=fit.crown;
        oval(skull,crown,{0,-.725,h-.018},{.343,.344,.192},0,1,28);
        oval(skull,edge,{0,-.978,h-.084},{.398,.314,.049},0,.735,28,6);
        bead(skull,edge,{0,-.729,h+.164},.048);
    }
    void luggage(int kind) {
        const double h=fit.back;
        if (kind==SCFlourishWayfinder) {
            // A bedroll with an open spiral on both end caps and two straps.
            oval(2,0xd9722b,{0,.312,h+.125},{.429,.178,.182},0,.63,22);
            for (double s:{-1.,1.}) {
                tube(2,cocoa,.037,28,[&](double u) {
                    return V3{s*.232,.312+.164*std::cos(circle*u),h+.125+.178*std::sin(circle*u)};
                },true);
                tube(2,milk,.015,30,[&](double u) {
                    return V3{s*.425,.312+.12*u*std::cos(2*circle*u),h+.125+.12*u*std::sin(2*circle*u)};
                });
            }
        } else if (kind==SCFlourishPicnic) {
            oval(2,wheat,{0,.308,h+.118},{.282,.24,.182},0,.38,18);
            oval(2,red,{0,.308,h+.254},{.307,.267,.061},0,.43,18);
            for (int j=-2;j<=2;++j)
                oval(2,white,{j*.105,.308,h+.267},{.026,.27,.049},0,.51,12);
            tube(2,cocoa,.028,22,[&](double t) {
                return V3{.217*std::cos(.5*circle*t),.287,h+.27+.176*std::sin(.5*circle*t)};
            });
        } else if (kind==SCFlourishRelay) {
            oval(2,navy,{0,.306,h+.101},{.296,.229,.178},0,.53,18);
            oval(2,red,{0,.309,h+.23},{.306,.243,.066},0,.55,18);
            stick(2,ink,{0,.337,h+.268},{0,.337,h+.58},.017);
            for (int i=0;i<12;i++) {
                const double u=i/12.;
                oval(2,i<3?milk:sun,{.267*u,.32+.026*std::sin(6*u),h+.493+.03*u},
                     {.026,.023,.082*(1.-u)+.008},0,.59,8);
            }
        }
    }
    void groveKit() {
        const double h=fit.crown;
        const int k=fit.kind;
        const auto c=V3{0,-.764,h};
        luggage(k);
        switch (k) {
        case SCFlourishScholar: {
            oval(skull,ink,c+V3{0,0,.039},{.26,.25,.158},0,.58,24);
            oval(skull,navy,c+V3{0,0,.191},{.351,.336,.042},-3,.21,24);
            bead(skull,sun,c+V3{0,0,.241},.049);
            tube(skull,sun,.018,22,[&](double u){
                return c+V3{.364*std::sin(1.5*u),-.395*std::sin(1.52*u),.242-.386*std::pow(u,7)};
            });
            oval(skull,sun,c+V3{.366,-.396,-.152},{.046,.043,.095},2,.64);
            break;
        }
        case SCFlourishRanger: case SCFlourishMarshal: {
            const bool deputy=k==SCFlourishMarshal;
            const RGB cap=deputy ? 0xbb6031 : 0x799743;
            oval(skull,cap,c+V3{0,0,-.039},{.509,.424,.062},0,1,30);
            oval(skull,cap,c+V3{0,0,.073},{.319,.294,.182},0,.64,24);
            ring(skull,deputy?cocoa:0x364632,c+V3{0,0,.067},.301,.04,.93);
            if (deputy) {
                for(int i=0;i<3;i++)
                    oval(skull,sun,c+V3{0,-.323,.068},{.047,.031,.122},60*i,.73,12);
                bead(skull,honey,c+V3{0,-.352,.068},.039);
            } else {
                badge(c+V3{0,-.318,.074},milk,leaf,.099);
                stick(skull,milk,c+V3{0,-.355,.025},c+V3{0,-.355,.125},.014);
                oval(skull,milk,c+V3{.027,-.354,.092},{.023,.015,.047},46);
            }
            break;
        }
        case SCFlourishEmber: {
            // Three toasted marshmallows and little caramel caps.
            stick(skull,cocoa,c+V3{-.409,-.017,-.032},c+V3{.39,.056,.174},.024);
            for (int i=-1;i<2;i++) {
                const auto p=c+V3{.211*i,-.023,.098+.052*i};
                oval(skull,milk,p,{.107,.135,.144},-14,.46,22);
                oval(skull,wheat,p+V3{0,-.016,.107},{.095,.113,.046},-14,.62);
            }
            for (int s:{-1,1}) bead(skull,cocoa,c+V3{.046*s,-.161,.08+.01*s},.021);
            break;
        }
        case SCFlourishDaisy: case SCFlourishTropics: case SCFlourishRose: {
            const bool garden=k==SCFlourishDaisy;
            const int n=garden?5:3;
            for (int i=0;i<n;i++) {
                const double u=i-(n-1)*.5;
                const V3 at=c+V3{u*(garden?.138:.151),-.21+.038*u*u,.034-.032*u*u};
                const auto hue=garden ? (i%2?0xffe39a:white) :
                    k==SCFlourishRose ? (i%2?0xf43268:0xfc8197) : (i%2?0xff5248:0xff983d);
                oval(skull,leaf,at+V3{0,.061,-.011},{.162,.099,.072},15*u,.92);
                petals(at,hue,k==SCFlourishRose?0xa91d4d:sun,(i==n/2?.913:.686)*(garden?.789:1),garden?7:5);
                if (k==SCFlourishTropics) {
                    stick(skull,milk,at,at+V3{.019,-.11,.046},.014);
                    bead(skull,sun,at+V3{.019,-.115,.046},.024);
                }
            }
            break;
        }
        case SCFlourishWire: {
            oval(skull,ink,c,{.376,.342,.044},0,.77,26);
            oval(skull,0xce233e,c+V3{0,0,.146},{.25,.241,.175},0,.38,24);
            ring(skull,sun,c+V3{0,0,.311},.227,.024,.948);
            ring(skull,ink,c+V3{0,0,.096},.243,.032,.962);
            sparkle(skull,c+V3{0,-.264,.144},.915,sun);
            break;
        }
        case SCFlourishTrick: {
            for(int n=-1;n<=1;n++) {
                const auto at=c+V3{n*.127,-.081-.04*(n==0),.116-.034*std::abs(n)};
                oval(skull,ink,at,{.124,.025,.195},n*24,.26,16);
                oval(skull,white,at+V3{0,-.021,0},{.114,.02,.181},n*24,.27,16);
                const RGB hue=n?navy:red;
                for (double s:{-1.,1.})
                    oval(skull,hue,at+V3{s*.024,-.049,.014},{.034,.013,.065},n*24+s*31);
            }
            break;
        }
        case SCFlourishFloat: {
            visor(white,navy);
            ring(skull,sun,c+V3{0,.034,.018},.323,.023,.985);
            badge(c+V3{0,-.298,.087},navy,sun,.092);
            stick(skull,navy,c+V3{0,-.329,.046},c+V3{0,-.329,.128},.014);
            stick(skull,navy,c+V3{-.038,-.329,.102},c+V3{.038,-.329,.102},.014);
            break;
        }
        case SCFlourishForage: {
            oval(skull,wheat,c+V3{0,0,.012},{.258,.242,.216},0,.86,28);
            oval(skull,cocoa,c+V3{0,0,.152},{.295,.266,.123},0,.73,28);
            for(int i=0;i<18;++i)
                bead(skull,0x733a24,c+V3{.26*std::cos(i*circle/18),.23*std::sin(i*circle/18),.099},.043);
            stick(skull,0x5c3622,c+V3{0,0,.227},c+V3{.058,.022,.386},.032);
            oval(skull,leaf,c+V3{.149,.043,.333},{.149,.069,.037},-19);
            break;
        }
        case SCFlourishRelay: case SCFlourishDash: {
            const bool race=k==SCFlourishDash;
            visor(race ? 0x1c958c:red,race ? ink:navy);
            if (race) {
                for (int i=-2;i<3;i++)
                    for (int j=0;j<2;j++)
                        oval(skull,(i+j)%2?white:ink,c+V3{i*.063,-.298+.015*i*i,.005+.055*j},
                            {.034,.022,.029},0,.2,8);
            } else {
                sparkle(skull,c+V3{0,-.306,.025},.92,sun);
            }
            break;
        }
        case SCFlourishPicnic: {
            oval(skull,0xe19123,c+V3{0,0,.04},{.322,.273,.146},-12,.72,24);
            bead(skull,0x976024,c+V3{-.04,0,.19},.061);
            petals(c+V3{.122,-.287,.064},sun,cocoa,.706,10);
            break;
        }
        case SCFlourishCinema: {
            oval(skull,red,c+V3{0,0,.104},{.213,.179,.167},0,.32,20);
            for (int n=-1;n<=1;n++)
                oval(skull,white,c+V3{n*.146,-.002,.112},{.032,.185,.159},0,.45);
            for (int j=0;j<8;j++) {
                const double t=circle*j/8;
                bead(skull,j%3?milk:0xffd98d,c+V3{.151*std::sin(t),.122*std::cos(t),.26+.024*std::cos(3*t)},.079);
            }
            bead(skull,white,c+V3{0,0,.31},.087);
            break;
        }
        case SCFlourishParade: {
            oval(skull,navy,c+V3{0,0,.093},{.222,.211,.171},0,.57);
            oval(skull,ink,c+V3{0,-.168,-.008},{.245,.187,.047});
            for(double dz:{.024,.212}) ring(skull,sun,c+V3{0,0,dz},.212,.022,.943);
            badge(c+V3{0,-.219,.118},sun,red,.079);
            oval(skull,red,c+V3{.126,0,.329},{.096,.06,.159},26);
            break;
        }
        case SCFlourishMidnight: {
            const auto at=c+V3{0,-.082,.147};
            oval(skull,sun,at,{.216,.067,.216},0,1,26);
            oval(skull,0x29224f,at+V3{.043,-.043,.038},{.182,.067,.18},0,1,26);
            sparkle(skull,at+V3{.031,-.127,.037},.784,milk);
            // A narrow fillet along the bottom holds the crescent to the head.
            oval(skull,plum,c,{.271,.221,.059});
            break;
        }
        case SCFlourishWayfinder: {
            visor(0x17605b,cocoa);
            const auto at=c+V3{0,-.297,.057};
            badge(at,sun,milk,.122);
            oval(skull,red,at+V3{.012,-.042,.023},{.022,.018,.063},24);
            oval(skull,navy,at+V3{-.016,-.042,-.031},{.022,.018,.055},24);
            break;
        }
        case SCFlourishBeekeeper: {
            oval(skull,honey,c,{.298,.258,.119},0,.64,20);
            for(int i=-1;i<=1;i++) {
                const auto at=c+V3{.142*i,-.203,.111+.107*(i==0)};
                tube(skull,sun,.029,6,[&](double t){
                    return at+V3{.097*std::cos(circle*t),0,.097*std::sin(circle*t)};
                },true);
                oval(skull,wheat,at,{.094,.017,.094});
            }
            break;
        }
        case SCFlourishSnug: {
            oval(skull,0x9a2538,c,{.326,.27,.26},0,.92,24);
            ring(skull,0xffedcd,c+V3{0,0,.033},.316,.052,.843);
            bead(skull,white,c+V3{0,0,.29},.11,16);
            for(int i=-3;i<=3;i++)
                bead(skull,milk,c+V3{.074*i,-.226+.011*i*i,.152+.032*(i%2)},.029);
            break;
        }
        }
    }
