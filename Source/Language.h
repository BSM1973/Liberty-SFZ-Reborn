 void captions(Graphics& g){
    auto title=[&](Box b,String value,float h=18.f){
        fill(g,b,back);text(g,b,value,h,white,true,true);
    };
    if(tab>=5||p.french){
        fill(g,{32,146,1135,63},back);
        const int xs[]={34,211,456,699,956,1165};
        StringArray labels{tr("Lecture","Play"),tr("Échantillon","Sample Lab"),"Modulation",tr("Jeu","Performance"),tr("Effets","FX Rack")};
        for(int i=0;i<5;i++)badge(g,{xs[i],149,xs[i+1]-xs[i]-6,56},labels[i]+"    0"+String(i+1),tab==i);
    }
    badge(g,{1173,149,192,56},tr("Couches","Layers")+"    06",tab==5);
    fill(g,{1372,146,449,63},back);
    badge(g,{1376,149,165,56},"MIDI    07",tab==6);
    badge(g,{1560,155,128,44},tr("Français","French"),p.french);
    badge(g,{1694,155,122,44},"English",!p.french);
    if(!p.french)return;
    title({79,263,221,35},tr("BIBLIOTHÈQUE",""));
    if(!category)badge(g,{44,387,315,44},tr("Toutes les catégories",""));
    badge(g,{44,943,315,51},tr("+ Ajouter des SFZ",""),true);
    title({1515,260,250,37},"INSTRUMENT A");
    title({1514,513,251,36},"MACROS DE JEU");
    title({1498,965,292,35},"MACROS GLOBALES",16);
    title({76,1044,254,31},"CLAVIER MIDI");
    title({1585,1046,229,30},tr("ENTRÉE MIDI",""),16);
    title({658,40,492,30},tr("Redécouvrez vos échantillons.",""),21);
    title({658,70,492,31},tr("Réinventez votre son.",""),21);
    if(tab<=1){
        title({439,250,492,33},p.selected<5?tr("MOTEUR  /  DÉMONSTRATION",""):"MOTEUR  /  SFZ",16);
        title({1281,311,148,34},"01  /  ONDE",16);
        if(!p.selected)title({420,335,665,31},tr("Piano feutré, doux et évolutif.",""),19);
        if(!zoom&&tab==0)title({983,750,171,38},"FILTRE");
        if(!zoom&&tab==1)title({450,750,510,38},tr("ÉDITION DE L’ÉCHANTILLON",""));
    }else if(tab==2){
        title({453,257,391,37},"OSCILLATEUR LFO");title({453,714,391,37},"MATRICE DE MODULATION");
        badge(g,{1313,712,108,41},"+ Lien");
    }else if(tab==3){
        title({453,257,435,37},tr("RÉPONSE À LA VÉLOCITÉ",""));title({453,714,391,37},"GESTION DES VOIX");
        badge(g,{1287,710,133,44},String(s.voices)+" voix");
    }else if(tab==4){
        title({453,257,391,37},tr("CHAÎNE D’EFFETS",""));
        int active=0;for(bool enabled:s.fx)if(enabled)++active;
        title({1280,260,140,34},String(active)+" / 10 ACTIFS",16);
    }
    const char* labels[]={"Niveau","Caractère","Mouvement","Espace","Texture","Attaque","Déclin","Maintien","Relâchement","Coupure","Résonance",
        "Début","Fin","Fondu","Transposition","Fréquence","Profondeur","Phase","Retard","Sensibilité","Pression","Plage","Glissé",
        "Saturation","Couleur","Mix saturation","Temps","Réinjection","Mix délai","Taille","Amortissement","Mix réverb.",
        "Granulaire","Gel","Taille du grain","Durée","Hauteur","Position aléatoire","Largeur stéréo",
        "Gain EQ 1","Gain EQ 2","Gain EQ 3","Gain EQ 4","Gain EQ 5","Gain EQ 6","Gain EQ 7","Gain EQ 8",
        "Seuil compresseur","Ratio compresseur","Attaque compresseur","Relâchement compresseur","Gain compresseur","Sidechain compresseur",
        "Vitesse chorus","Profondeur chorus","Mix chorus","Largeur chorus",
        "Vitesse phaser","Profondeur phaser","Feedback phaser","Mix phaser",
        "Vitesse flanger","Profondeur flanger","Feedback flanger","Mix flanger",
        "Hauteur shimmer","Feedback shimmer","Mix shimmer","Bits crusher","Fréquence crusher","Mix crusher",
        "Limiteur master","Seuil limiteur","Relâchement limiteur"};
    static_assert(sizeof(labels)/sizeof(labels[0])==Count);
    for(auto d:knobs){
        if(!d.id||(zoom&&d.x<1450))continue;
        bool big=d.id<=Texture;
        int w=big?152:tab==0&&d.id<=Release?110:180;
        Box b(d.x-w/2,d.y+(big?58:33),w,27);
        fill(g,b,back);text(g,b,String::fromUTF8(labels[d.id]),big?20.f:16.f,white,true);
    }
 }
 void words(){
    search.setTextToShowWhenEmpty(tr("Chercher un instrument","Search instruments"),Colour(0xff9aafc9));
    modes=StringArray{tr("Classique","Classic"),tr("Unique","One shot"),tr("Boucle","Loop")};
    waves=StringArray{tr("Sinus","Sine"),"Triangle",tr("Scie","Saw"),tr("Carré","Square")};
    curves=StringArray{tr("Naturelle","Natural"),tr("Douce","Soft"),tr("Dure","Hard"),tr("Fixe","Fixed")};
    sources=StringArray{"LFO 1",tr("Vélocité","Velocity"),tr("Molette","Mod wheel"),tr("Pression","Pressure")};
    targets=StringArray{tr("Coupure","Filter cutoff"),"Texture",tr("Hauteur","Pitch"),"Volume",tr("Panoramique","Pan")};
    effects=StringArray{tr("Saturateur","Saturator"),tr("Délai ping-pong","Ping-Pong Delay"),tr("Réverbération","Reverb"),"EQ 8 bandes","Compresseur","Chorus","Phaser","Flanger","Shimmer","Bitcrusher"};
 }
