"""What the almanac says about the plants of LOS ORÍGENES, in the six languages the game ships.

All of these lines are ours: plants of the first game that already lived through the second one.
A plant that does the same as in PvZ 2 keeps the game's own explanation of what it does; the
ones that changed have theirs in CHANGED and FOOD.
"""
from __future__ import annotations

LANGUAGES = ("es-es", "en-us", "fr-fr", "de-de", "it-it", "pt-br")
FLAVOR = {
    "peashooter": (
        "¿What? ¿Esto es un déjà vu? Lanzaguisantes juraría que ya defendió este jardín. \"Fui a Egipto, al Oeste y al futuro\", dice, \"y resulta que lo peligroso era volver a casa\".",
        "Wait, is this déjà vu? Peashooter could swear he has defended this lawn before. \"I went to Egypt, the West and the future,\" he says, \"and the dangerous part was coming home.\"",
        "Attendez, c'est du déjà-vu ? Pisto-pois jurerait avoir déjà défendu ce jardin. « J'ai fait l'Égypte, le Far West et le futur, et le plus dangereux, c'était de rentrer à la maison. »",
        "Moment, ist das ein Déjà-vu? Die Erbsenkanone könnte schwören, diesen Rasen schon verteidigt zu haben. „Ägypten, Wilder Westen, Zukunft ... und gefährlich wurde es erst zu Hause.“",
        "Aspetta, è un déjà vu? Sparasemi giurerebbe di aver già difeso questo giardino. \"Sono stato in Egitto, nel West e nel futuro, e il pericolo era tornare a casa.\"",
        "Peraí, isso é um déjà vu? O Disparervilha jura que já defendeu este jardim. \"Fui ao Egito, ao Velho Oeste e ao futuro, e o perigoso era voltar pra casa.\""),
    "sunflower": (
        "Girasol volvió a su primera maceta y todo le pareció más pequeño. Sigue bailando la misma canción. En el futuro le enseñaron pasos nuevos, pero aquí nadie los entiende.",
        "Sunflower came back to her first flower bed and everything looked smaller. She still sways to the same song. She learned new moves in the future, but nobody here gets them.",
        "Tournesol a retrouvé son premier parterre, et tout lui a paru plus petit. Elle danse toujours sur la même chanson. Le futur lui a appris de nouveaux pas, mais ici personne ne les comprend.",
        "Die Sonnenblume kam in ihr erstes Beet zurück, und alles wirkte kleiner. Sie wippt noch zum selben Lied. In der Zukunft lernte sie neue Schritte, aber hier versteht sie keiner.",
        "Girasole è tornata nella sua prima aiuola e tutto le è sembrato più piccolo. Balla ancora la stessa canzone. Nel futuro ha imparato passi nuovi, ma qui non li capisce nessuno.",
        "A Girassol voltou ao seu primeiro canteiro e tudo pareceu menor. Ainda dança a mesma música. No futuro aprendeu passos novos, mas aqui ninguém entende."),
    "cherry_bomb": (
        "\"¿Volvemos a explotar?\", pregunta una. \"Llevamos años explotando\", dice la otra. Las cerezas han reventado en once épocas distintas y siguen discutiendo quién enciende la mecha.",
        "\"Shall we explode again?\" says one. \"We've been exploding for years,\" says the other. The cherries have blown up in eleven different eras and still argue over who lights the fuse.",
        "« On explose encore ? » dit l'une. « Ça fait des années qu'on explose », répond l'autre. Onze époques plus tard, les cerises se disputent toujours pour allumer la mèche.",
        "„Explodieren wir wieder?“, fragt die eine. „Das machen wir seit Jahren“, sagt die andere. Nach elf Epochen streiten die Kirschen noch immer, wer die Lunte anzündet.",
        "\"Esplodiamo ancora?\" chiede una. \"Sono anni che esplodiamo\", risponde l'altra. Dopo undici epoche le ciliegie litigano ancora su chi accende la miccia.",
        "\"Vamos explodir de novo?\", pergunta uma. \"Faz anos que explodimos\", diz a outra. Depois de onze épocas, as cerejas ainda discutem quem acende o pavio."),
    "wallnut": (
        "Nuez conoció a los zombis de medio mundo y todos hacían lo mismo: morderla. \"Al menos estos ya me caían bien\", dice. Guarda una marca de diente como recuerdo.",
        "Wall-nut has met zombies from all over history, and they all did the same thing: bite. \"At least I already liked these ones,\" he says. He keeps one tooth mark as a souvenir.",
        "Noix a rencontré des zombies de toute l'histoire, et tous faisaient pareil : mordre. « Au moins, ceux-là, je les connaissais », dit-il. Il garde une trace de dent en souvenir.",
        "Die Walnuss traf Zombies aus allen Zeiten, und alle taten dasselbe: beißen. „Die hier mochte ich wenigstens schon“, sagt sie. Einen Zahnabdruck behält sie als Andenken.",
        "Noce ha incontrato zombi di ogni epoca, e tutti facevano la stessa cosa: mordere. \"Almeno questi mi stavano già simpatici\", dice. Conserva il segno di un dente come ricordo.",
        "A Noz conheceu zumbis de toda a história, e todos faziam o mesmo: morder. \"Pelo menos destes eu já gostava\", diz. Guarda uma marca de dente de lembrança."),
    "potatomine": (
        "Papapum tarda quince segundos en armarse y cinco años en contar su viaje. \"Estuve enterrada en Egipto\", empieza. Nadie se queda hasta el final. Por lo de la explosión.",
        "Potato Mine takes a while to arm and even longer to tell you about the trip. \"I was buried in Egypt,\" it begins. Nobody stays for the end. Because of the explosion.",
        "Patate Mine met du temps à s'armer, et encore plus à raconter son voyage. « J'étais enterrée en Égypte... » Personne ne reste jusqu'au bout. À cause de l'explosion.",
        "Die Kartoffelmine braucht lange zum Scharfmachen und noch länger, um von der Reise zu erzählen. „Ich lag in Ägypten vergraben ...“ Bis zum Ende bleibt keiner. Wegen der Explosion.",
        "Patata Mina ci mette un po' ad armarsi, e ancora di più a raccontare il viaggio. \"Ero sepolta in Egitto...\" Nessuno resta fino alla fine. Per via dell'esplosione.",
        "A Batata-mina demora para armar e mais ainda para contar a viagem. \"Fiquei enterrada no Egito...\" Ninguém fica até o fim. Por causa da explosão."),
    "snowpea": (
        "Hielaguisantes se fue de vacaciones a las Cuevas Heladas y pasó calor. Ha vuelto a casa a enfriar lo de siempre, que es lo que de verdad le llena.",
        "Snow Pea went on holiday to an ice age and found it a bit warm. He is back home chilling the usual crowd, which is what truly fulfills him.",
        "Pois sibérien est parti en vacances à l'ère glaciaire et a trouvé ça un peu tiède. Il est rentré refroidir les habitués : c'est sa vraie vocation.",
        "Die Schnee-Erbse machte Urlaub in der Eiszeit und fand es etwas warm. Nun kühlt sie zu Hause wieder die üblichen Gäste. Das erfüllt sie wirklich.",
        "Sparasemi gelato è andato in vacanza nell'era glaciale e l'ha trovata tiepida. È tornato a casa a raffreddare i soliti noti, la cosa che lo appaga davvero.",
        "A Ervilha de Neve passou férias na era do gelo e achou meio quente. Voltou para casa para esfriar os de sempre, que é o que a realiza."),
    "repeater": (
        "Repetidora vuelve a estar aquí. Repetidora vuelve a estar aquí. Perdón, es que lo cuenta todo dos veces, y con el viaje en el tiempo ya van cuatro.",
        "Repeater is back. Repeater is back. Sorry, he says everything twice, and with time travel that makes four.",
        "Pisto-pois double est de retour. Pisto-pois double est de retour. Pardon, il dit tout deux fois, et avec le voyage dans le temps, ça fait quatre.",
        "Der Doppelschütze ist zurück. Der Doppelschütze ist zurück. Verzeihung, er sagt alles zweimal, und mit Zeitreise sind es vier.",
        "Ripetitore è tornato. Ripetitore è tornato. Scusate, dice tutto due volte, e con i viaggi nel tempo fanno quattro.",
        "O Repetidor voltou. O Repetidor voltou. Desculpe, ele diz tudo duas vezes, e com a viagem no tempo já são quatro."),
    "chomper": (
        "Planta carnívora se comió a un pirata, a un vaquero y a medio robot. \"Lo de casa sabe mejor\", asegura. Tarda en decirlo: está masticando.",
        "Chomper has eaten a pirate, a cowboy and half a robot. \"Home cooking is better,\" he insists. It takes him a while to say it: he is chewing.",
        "Carnivore a mangé un pirate, un cow-boy et la moitié d'un robot. « Rien ne vaut la cuisine maison », affirme-t-elle. Ça prend du temps : elle mâche.",
        "Der Mampfer fraß einen Piraten, einen Cowboy und einen halben Roboter. „Zu Hause schmeckt's am besten“, meint er. Das dauert etwas: Er kaut noch.",
        "Masticatutto ha mangiato un pirata, un cowboy e mezzo robot. \"La cucina di casa è meglio\", assicura. Ci mette un po' a dirlo: sta masticando.",
        "A Carnívora comeu um pirata, um caubói e meio robô. \"Comida de casa é melhor\", garante. Demora para dizer: está mastigando."),
    "puffshroom": (
        "Sigue siendo gratis. En la Edad Media intentó cobrar entrada y se rieron de su sombrero. Aquí nadie se ríe: es la primera en llegar a todas las noches.",
        "Still free. He tried charging admission in the Dark Ages and they laughed at his cap. Nobody laughs here: he is always the first to show up at night.",
        "Toujours gratuit. Au Moyen Âge, il a voulu faire payer l'entrée et on a ri de son chapeau. Ici personne ne rit : il est toujours le premier arrivé la nuit.",
        "Immer noch gratis. Im Mittelalter wollte er Eintritt nehmen, da lachten alle über seinen Hut. Hier lacht keiner: Nachts ist er stets als Erster da.",
        "È ancora gratis. Nel Medioevo ha provato a far pagare l'ingresso e hanno riso del suo cappello. Qui non ride nessuno: di notte è sempre il primo.",
        "Continua grátis. Na Idade Média tentou cobrar entrada e riram do chapéu dele. Aqui ninguém ri: à noite é sempre o primeiro a chegar."),
    "sunshroom": (
        "Seta solar descubrió la Edad Media y pensó: \"¡Otra vez de noche!\". Volvió al jardín de siempre y pensó lo mismo. Está creciendo, no le metáis prisa.",
        "Sun-shroom got to the Dark Ages and thought, \"Night again!\" She came back to the old lawn and thought exactly the same. She is growing, don't rush her.",
        "Champi-soleil est arrivé au Moyen Âge : « Encore la nuit ! » De retour au vieux jardin, il s'est dit la même chose. Il grandit, ne le pressez pas.",
        "Der Sonnenpilz kam ins Mittelalter und dachte: „Schon wieder Nacht!“ Zurück im alten Garten dachte er dasselbe. Er wächst noch, nicht drängeln.",
        "Fungo solare è arrivato nel Medioevo: \"Ancora notte!\" È tornato al vecchio giardino e ha pensato lo stesso. Sta crescendo, non mettetegli fretta.",
        "O Cogumelo solar chegou à Idade Média: \"Noite de novo!\" Voltou ao velho jardim e pensou o mesmo. Está crescendo, sem pressa."),
    "fumeshroom": (
        "Humoseta dejó la banda de los castillos para volver con su grupo de toda la vida. El humo es el mismo. El eco de la mazmorra, dice, no se puede fingir.",
        "Fume-shroom left the castle gig to rejoin the old band. The fumes are the same. The dungeon echo, he says, you just can't fake.",
        "Champi-fumée a quitté son groupe du château pour retrouver ses vieux copains. La fumée est la même. L'écho du donjon, dit-il, ça ne s'imite pas.",
        "Der Rauchpilz verließ die Burgband und kehrte zur alten Truppe zurück. Der Rauch ist derselbe. Den Hall im Kerker, sagt er, kann man nicht nachmachen.",
        "Fungo fumogeno ha lasciato il gruppo del castello per tornare con la vecchia banda. Il fumo è lo stesso. L'eco della prigione, dice, non si può imitare.",
        "O Cogumelo-fumaça largou a banda do castelo para voltar ao velho grupo. A fumaça é a mesma. O eco da masmorra, diz ele, não dá para imitar."),
    "gravebuster": (
        "En Egipto se comió una pirámide pequeña. O eso cuenta. Las lápidas de aquí le saben a infancia: secas, con un toque de musgo.",
        "In Egypt he ate a small pyramid. Or so he says. The tombstones here taste like childhood: dry, with a hint of moss.",
        "En Égypte, il a mangé une petite pyramide. C'est ce qu'il dit. Les tombes d'ici ont un goût d'enfance : sèches, avec une pointe de mousse.",
        "In Ägypten aß er eine kleine Pyramide. Sagt er. Die Grabsteine hier schmecken nach Kindheit: trocken, mit einem Hauch Moos.",
        "In Egitto ha mangiato una piccola piramide. Così racconta. Le lapidi di qui sanno d'infanzia: secche, con una punta di muschio.",
        "No Egito comeu uma pequena pirâmide. É o que ele conta. As lápides daqui têm gosto de infância: secas, com um toque de musgo."),
    "hypnoshroom": (
        "\"Vas a olvidar que ya estuviste aquí\", le dijo al jugador. Y funcionó. Por eso todo esto te suena tanto y no sabes por qué.",
        "\"You will forget you have been here before,\" he told the player. And it worked. That is why all of this feels so familiar and you can't say why.",
        "« Vous allez oublier que vous êtes déjà venu ici », dit-il un jour au joueur. Ça a marché. Voilà pourquoi tout ceci vous semble si familier.",
        "„Du wirst vergessen, dass du schon einmal hier warst“, sagte er einst. Es hat geklappt. Darum kommt dir das alles so bekannt vor.",
        "\"Dimenticherai di essere già stato qui\", disse una volta al giocatore. Ha funzionato. Ecco perché tutto ti sembra così familiare.",
        "\"Você vai esquecer que já esteve aqui\", disse ele ao jogador. E funcionou. Por isso tudo isto parece tão familiar."),
    "scaredyshroom": (
        "Le dijeron que volvía a casa, donde no hay nada que temer. Era mentira. Ahora tiene miedo de los zombis, de los viajes en el tiempo y de la palabra \"nostalgia\".",
        "They told him he was going home, where there is nothing to fear. It was a lie. Now he is afraid of zombies, time travel and the word \"nostalgia\".",
        "On lui avait dit qu'il rentrait chez lui, là où il n'y a rien à craindre. C'était faux. Il a maintenant peur des zombies, du temps et du mot « nostalgie ».",
        "Man sagte ihm, zu Hause gäbe es nichts zu fürchten. Gelogen. Nun fürchtet er Zombies, Zeitreisen und das Wort „Nostalgie“.",
        "Gli avevano detto che a casa non c'era nulla da temere. Bugia. Ora ha paura degli zombi, dei viaggi nel tempo e della parola \"nostalgia\".",
        "Disseram que ele voltaria para casa, onde não há o que temer. Mentira. Agora tem medo de zumbis, de viagens no tempo e da palavra \"nostalgia\"."),
    "iceshroom": (
        "Aquí todavía congela el jardín entero, como en los viejos tiempos. Frunce el ceño porque alguien le dijo que en otra época pegaba puñetazos. \"No fui yo\", responde. Frío.",
        "Here he still freezes the whole lawn, like in the good old days. He frowns because someone said that in another era he throws punches. \"Wasn't me,\" he says. Coldly.",
        "Ici, il gèle encore tout le jardin, comme au bon vieux temps. Il fronce les sourcils : on lui a dit qu'ailleurs il donnait des coups de poing. « Pas moi. » Froidement.",
        "Hier friert er noch den ganzen Rasen ein, wie in alten Zeiten. Er runzelt die Stirn: In einer anderen Epoche soll er Fäuste schwingen. „Ich nicht“, sagt er. Eiskalt.",
        "Qui congela ancora tutto il giardino, come ai bei tempi. È accigliato: gli hanno detto che in un'altra epoca tira pugni. \"Non ero io\", risponde. Gelido.",
        "Aqui ele ainda congela o jardim inteiro, como nos velhos tempos. Franze a testa: disseram que em outra época dá socos. \"Não fui eu\", responde. Frio."),
    "doomshroom": (
        "La más bestia del vecindario y lo sabe. \"Yo ya acabé con este jardín una vez\", susurra. El césped todavía se acuerda. El césped tiembla.",
        "The mightiest thing in the neighborhood, and it knows. \"I ended this lawn once already,\" it whispers. The grass remembers. The grass trembles.",
        "La plus redoutable du quartier, et elle le sait. « J'ai déjà anéanti ce jardin une fois », murmure-t-elle. Le gazon s'en souvient. Le gazon tremble.",
        "Das Gewaltigste in der Nachbarschaft, und er weiß es. „Ich habe diesen Rasen schon einmal beendet“, flüstert er. Das Gras erinnert sich. Das Gras zittert.",
        "Il più potente del vicinato, e lo sa. \"Questo giardino l'ho già finito una volta\", sussurra. L'erba se lo ricorda. L'erba trema.",
        "O mais poderoso da vizinhança, e sabe disso. \"Eu já acabei com este jardim uma vez\", sussurra. A grama lembra. A grama treme."),
    "lilypad": (
        "Después de sostener medio ejército en la Gran Ola, una piscina le parece un spa. No se queja nunca. Bueno, una vez, cuando le pusieron encima una nuez.",
        "After holding up half an army at the beach, a swimming pool feels like a spa. Lily Pad never complains. Well, once, when they put a Wall-nut on top.",
        "Après avoir porté une demi-armée à la plage, une piscine lui fait l'effet d'un spa. Nénuphar ne se plaint jamais. Enfin, une fois : on lui avait posé une noix dessus.",
        "Nach einer halben Armee am Strand fühlt sich der Pool wie ein Spa an. Das Seerosenblatt klagt nie. Gut, einmal, da stand eine Walnuss darauf.",
        "Dopo aver retto mezzo esercito in spiaggia, una piscina le sembra una spa. Ninfea non si lamenta mai. Beh, una volta, con una noce sopra.",
        "Depois de sustentar meio exército na praia, uma piscina parece um spa. A Vitória-régia nunca reclama. Bem, uma vez, com uma noz em cima."),
    "squash": (
        "Apisonaflor aplastó a un caballero con armadura y dice que crujía mejor que un cono. Los de la vieja escuela, eso sí, tienen más rebote.",
        "Squash once flattened a knight in full armor and says it had a better crunch than a cone. The old-school ones do have more bounce, though.",
        "Écrabouilleur a aplati un chevalier en armure : ça croque mieux qu'un cône, dit-il. Mais ceux de la vieille école rebondissent davantage.",
        "Der Zerquetscher plättete einst einen Ritter in voller Rüstung: Das knirschte besser als jeder Kegel. Die alte Schule federt dafür mehr.",
        "Schiacciazucca ha spianato un cavaliere in armatura: scricchiolava meglio di un cono, dice. Quelli della vecchia scuola però rimbalzano di più.",
        "O Esmagador achatou um cavaleiro de armadura e disse que estalava melhor que um cone. Os da velha guarda, porém, quicam mais."),
    "threepeater": (
        "Las tres cabezas recuerdan el pasado de forma distinta. Una dice que era mejor, otra que era peor y la tercera que ya han tenido esta conversación.",
        "The three heads remember the past differently. One says it was better, one says it was worse, and the third says they have had this conversation before.",
        "Les trois têtes se souviennent différemment du passé. C'était mieux, dit l'une. C'était pire, dit l'autre. On a déjà eu cette discussion, dit la troisième.",
        "Die drei Köpfe erinnern sich verschieden an früher. Besser, sagt einer. Schlechter, sagt der andere. Das hatten wir schon, sagt der dritte.",
        "Le tre teste ricordano il passato in modo diverso. Era meglio, dice una. Era peggio, dice l'altra. Ne abbiamo già parlato, dice la terza.",
        "As três cabeças lembram o passado de jeitos diferentes. Era melhor, diz uma. Era pior, diz outra. Já tivemos esta conversa, diz a terceira."),
    "tanglekelp": (
        "Zampalga probó el mar abierto y volvió. \"Demasiada gente\", dice. En la piscina conoce cada baldosa, y cada pie.",
        "Tangle Kelp tried the open sea and came back. \"Too crowded,\" it says. In the pool it knows every tile, and every foot.",
        "Algue a essayé la pleine mer, puis elle est rentrée. « Trop de monde. » Dans la piscine, elle connaît chaque carreau, et chaque pied.",
        "Der Seetang versuchte es im offenen Meer und kam zurück. „Zu voll.“ Im Pool kennt er jede Fliese und jeden Fuß.",
        "Alga ha provato il mare aperto ed è tornata. \"Troppa gente\", dice. In piscina conosce ogni piastrella, e ogni piede.",
        "A Alga tentou o mar aberto e voltou. \"Gente demais\", diz. Na piscina conhece cada azulejo, e cada pé."),
    "jalapeno": (
        "Oyó que hay un chile negro que mide lo difícil que es un mundo. \"Es primo mío\", presume. Son familia lejana, pero arden igual.",
        "He heard there is a black chili that marks how hard a world is. \"He's my cousin,\" he brags. Distant family, same temper.",
        "On lui a parlé d'un piment noir qui mesure la difficulté d'un monde. « C'est mon cousin », se vante-t-il. Famille éloignée, même caractère.",
        "Er hörte von einer schwarzen Chili, die zeigt, wie schwer eine Welt ist. „Mein Cousin“, prahlt er. Entfernte Verwandte, gleiches Temperament.",
        "Ha sentito di un peperoncino nero che misura quanto è difficile un mondo. \"È mio cugino\", si vanta. Parenti lontani, stesso caratterino.",
        "Ouviu falar de uma pimenta negra que mede a dificuldade de um mundo. \"É meu primo\", gaba-se. Parentes distantes, mesmo gênio."),
    "spikeweed": (
        "Los barcos pirata tenían el suelo de madera y le daban pena. El césped, en cambio, es de confianza. Pisadlo, pisadlo.",
        "Pirate ships had wooden decks and he felt bad about scratching them. A lawn, on the other hand, is a lawn. Go on, step on it.",
        "Les ponts des pirates étaient en bois, il avait peur de les rayer. Une pelouse, au moins, c'est une pelouse. Allez-y, marchez dessus.",
        "Piratenschiffe hatten Holzdecks, die wollte er nicht zerkratzen. Rasen ist dagegen Rasen. Nur zu, tretet drauf.",
        "Le navi pirata avevano il ponte di legno e gli spiaceva graffiarlo. Un prato, invece, è un prato. Prego, calpestatelo.",
        "Navios piratas tinham convés de madeira, e ele tinha dó de riscar. Já um gramado é um gramado. Podem pisar."),
    "torchwood": (
        "Plantorcha lleva encendido desde el primer juego. Nadie sabe quién lo prendió. Él tampoco, y empieza a ser tarde para preguntar.",
        "Torchwood has been burning since the first game. Nobody knows who lit him. Neither does he, and it is getting late to ask.",
        "Souche ardente brûle depuis le premier jeu. Personne ne sait qui l'a allumée. Elle non plus, et il se fait tard pour demander.",
        "Der Fackelstumpf brennt seit dem ersten Spiel. Keiner weiß, wer ihn angezündet hat. Er auch nicht, und langsam ist es zu spät zum Fragen.",
        "Torciatronco brucia dal primo gioco. Nessuno sa chi lo ha acceso. Nemmeno lui, e ormai è tardi per chiedere.",
        "O Tocha-tronco arde desde o primeiro jogo. Ninguém sabe quem o acendeu. Nem ele, e já está ficando tarde para perguntar."),
    "tallnut": (
        "Fue alta en el Oeste y es alta aquí. Desde arriba ve el jardín de al lado, el tejado y, los días claros, el año que viene.",
        "Tall-nut was tall in the Wild West and is tall here. From up there he can see next door, the roof and, on clear days, next year.",
        "Grande noix était grande au Far West, elle l'est ici aussi. De là-haut, elle voit le voisin, le toit et, par temps clair, l'année prochaine.",
        "Groß im Wilden Westen, groß auch hier. Von oben sieht die Riesennuss den Nachbargarten, das Dach und an klaren Tagen das nächste Jahr.",
        "Era alta nel West ed è alta qui. Da lassù vede il vicino, il tetto e, nei giorni sereni, l'anno prossimo.",
        "Era alta no Velho Oeste e é alta aqui. Lá de cima vê o vizinho, o telhado e, em dias claros, o ano que vem."),
    "seashroom": (
        "Nunca ha visto el mar. Se lo contó un nenúfar que volvió de vacaciones, y desde entonces enseña una foto de la piscina y dice: \"Más o menos\".",
        "Never seen the sea. A lily pad came back from holiday and described it, and now Sea-shroom shows people a photo of the pool and says, \"More or less.\"",
        "Il n'a jamais vu la mer. Un nénuphar la lui a racontée, et depuis il montre une photo de la piscine en disant : « À peu près ça. »",
        "Er hat das Meer nie gesehen. Ein Seerosenblatt erzählte ihm davon. Seither zeigt er ein Foto vom Pool und sagt: „So ungefähr.“",
        "Non ha mai visto il mare. Gliel'ha raccontato una ninfea, e da allora mostra una foto della piscina e dice: \"Più o meno.\"",
        "Nunca viu o mar. Uma vitória-régia contou como era, e agora ele mostra uma foto da piscina e diz: \"Mais ou menos.\""),
    "cactus": (
        "Pincha por fuera, blandita por dentro. En el Oeste la confundieron con el decorado. Aquí, por fin, alguien la riega.",
        "Prickly outside, soft inside. In the Wild West they took her for scenery. Here, at last, somebody waters her.",
        "Piquante dehors, tendre dedans. Au Far West, on la prenait pour le décor. Ici, enfin, quelqu'un l'arrose.",
        "Außen stachlig, innen weich. Im Wilden Westen hielt man sie für Kulisse. Hier wird sie endlich gegossen.",
        "Spinosa fuori, tenera dentro. Nel West la scambiavano per lo sfondo. Qui, finalmente, qualcuno la annaffia.",
        "Espinhosa por fora, mole por dentro. No Velho Oeste a confundiam com o cenário. Aqui, enfim, alguém a rega."),
    "blover": (
        "En el futuro sopló un robot volador hasta el siglo siguiente. Aquí sopla la niebla. \"Es menos épico\", admite, \"pero se ve mejor\".",
        "In the future he blew a flying robot into the next century. Here he blows away fog. \"Less epic,\" he admits, \"but the view is better.\"",
        "Dans le futur, il a soufflé un robot volant jusqu'au siècle suivant. Ici, il chasse le brouillard. « Moins épique, mais on y voit mieux. »",
        "In der Zukunft pustete er einen Flugroboter ins nächste Jahrhundert. Hier pustet er Nebel weg. „Weniger episch, aber bessere Sicht.“",
        "Nel futuro ha soffiato un robot volante nel secolo dopo. Qui soffia via la nebbia. \"Meno epico, ma si vede meglio.\"",
        "No futuro soprou um robô voador para o século seguinte. Aqui sopra a neblina. \"Menos épico, mas a vista é melhor.\""),
    "splitpea": (
        "Una cabeza mira al futuro y la otra al pasado. Llevan todo el viaje discutiendo hacia dónde está casa. Las dos tenían razón.",
        "One head looks to the future, the other to the past. They argued the whole trip about which way home was. Both were right.",
        "Une tête regarde l'avenir, l'autre le passé. Tout le voyage, elles se sont disputées sur la direction de la maison. Elles avaient raison toutes les deux.",
        "Ein Kopf blickt in die Zukunft, der andere in die Vergangenheit. Die ganze Reise stritten sie, wo zu Hause ist. Beide hatten recht.",
        "Una testa guarda al futuro, l'altra al passato. Per tutto il viaggio hanno litigato su dove fosse casa. Avevano ragione entrambe.",
        "Uma cabeça olha para o futuro, a outra para o passado. Discutiram a viagem inteira onde ficava a casa. As duas tinham razão."),
    "starfruit": (
        "Conoció a Boomerang y se quedó pensando: \"Lo suyo vuelve. Lo mío se va en cinco direcciones\". Desde entonces mira el cielo por si acaso.",
        "He met Bloomerang and it got him thinking: \"His come back. Mine leave in five directions.\" He has been watching the sky ever since, just in case.",
        "Il a rencontré Boomerang et s'est dit : « Les siens reviennent. Les miens partent dans cinq directions. » Depuis, il surveille le ciel, au cas où.",
        "Sie traf den Bumerang und grübelte: „Seine kommen zurück. Meine fliegen in fünf Richtungen davon.“ Seitdem schaut sie zum Himmel, für alle Fälle.",
        "Ha conosciuto Boomerang e ci ha pensato su: \"I suoi tornano. I miei partono in cinque direzioni.\" Da allora guarda il cielo, non si sa mai.",
        "Conheceu o Bumerangue e ficou pensando: \"Os dele voltam. Os meus vão em cinco direções.\" Desde então olha para o céu, por via das dúvidas."),
    "pumpkin": (
        "Todos se meten dentro de Calabaza cuando hay lío. En el viaje llevó a tres plantas de polizones y no dijo nada hasta llegar a casa.",
        "Everyone hides inside Pumpkin when things get rough. On the trip he carried three stowaways and said nothing until they got home.",
        "Tout le monde se cache dans Citrouille quand ça chauffe. Pendant le voyage, elle a transporté trois passagers clandestins sans rien dire.",
        "Wenn es brenzlig wird, verstecken sich alle im Kürbis. Auf der Reise hatte er drei blinde Passagiere und schwieg bis nach Hause.",
        "Tutti si nascondono dentro Zucca quando c'è aria di guai. In viaggio ha portato tre clandestini e non ha detto nulla fino a casa.",
        "Todos se escondem dentro da Abóbora quando a coisa aperta. Na viagem levou três clandestinos e não disse nada até chegar em casa."),
    "magnetshroom": (
        "En la Edad Media se quedó pegada a un castillo durante una semana. Los cubos y los cascos del barrio son más manejables. Y más sinceros.",
        "In the Dark Ages he was stuck to a castle for a week. Neighborhood buckets and helmets are easier to handle. And more honest.",
        "Au Moyen Âge, il est resté collé à un château pendant une semaine. Les seaux et les casques du quartier sont plus faciles à vivre. Et plus sincères.",
        "Im Mittelalter klebte er eine Woche an einer Burg. Eimer und Helme aus der Nachbarschaft sind handlicher. Und ehrlicher.",
        "Nel Medioevo è rimasto attaccato a un castello per una settimana. I secchi e gli elmetti del quartiere sono più gestibili. E più sinceri.",
        "Na Idade Média ficou grudado num castelo por uma semana. Os baldes e capacetes do bairro são mais fáceis de lidar. E mais sinceros."),
    "cabbagepult": (
        "Lanza coles desde antes de que hubiera estrellas que ganar. \"¿Que ahora se sube de nivel?\", pregunta. \"Yo es que nací sabiendo\".",
        "He was lobbing cabbages before there was anything to level up. \"You level up now?\" he asks. \"I was born knowing how.\"",
        "Il lançait des choux bien avant qu'on parle de niveaux. « On monte de niveau, maintenant ? Moi, je suis né en sachant. »",
        "Er schleuderte Kohl, lange bevor es Stufen gab. „Man steigt jetzt auf?“, fragt er. „Ich konnte das von Geburt an.“",
        "Lanciava cavoli prima che esistessero i livelli. \"Adesso si sale di livello?\" chiede. \"Io sono nato imparato.\"",
        "Ele já lançava repolhos antes de existirem níveis. \"Agora sobe de nível?\", pergunta. \"Eu nasci sabendo.\""),
    "kernelpult": (
        "En el barco pirata todos querían su mantequilla. En casa también. Lanzamaíz empieza a sospechar que no le quieren por el maíz.",
        "Everybody on the pirate ship wanted his butter. Everybody at home does too. Kernel-pult is starting to suspect it was never about the corn.",
        "Sur le bateau pirate, tout le monde voulait son beurre. À la maison aussi. Il commence à croire que ce n'est pas pour le maïs qu'on l'aime.",
        "Auf dem Piratenschiff wollten alle seine Butter. Zu Hause auch. Langsam ahnt er, dass es nie um den Mais ging.",
        "Sulla nave pirata volevano tutti il suo burro. A casa pure. Comincia a sospettare che non sia per il mais.",
        "No navio pirata todos queriam a manteiga dele. Em casa também. Começa a suspeitar que nunca foi pelo milho."),
    "garlic": (
        "En los ochenta estuvo de moda. Aquí lo ponen en una esquina, lo muerden una vez y todos se cambian de sitio. \"Esto sí es respeto\", dice.",
        "He was big in the eighties. Here they put him in a corner, take one bite and everybody changes seats. \"Now that is respect,\" he says.",
        "Il était à la mode dans les années 80. Ici, on le met dans un coin, on le mord une fois et tout le monde change de place. « Ça, c'est du respect. »",
        "In den Achtzigern war er angesagt. Hier stellt man ihn in die Ecke, beißt einmal ab, und alle wechseln den Platz. „Das ist Respekt“, sagt er.",
        "Negli anni Ottanta era di moda. Qui lo mettono in un angolo, un morso e tutti cambiano posto. \"Questo sì che è rispetto\", dice.",
        "Fez sucesso nos anos oitenta. Aqui o põem num canto, dão uma mordida e todos trocam de lugar. \"Isso sim é respeito\", diz."),
    "marigold": (
        "Era la que salía cuando no salía nada. No dispara, no aguanta y no asusta. Eso sí, suelta monedas. Y con Nutrientes... con Nutrientes se jubila medio jardín.",
        "She was the one you got when you got nothing. She can't shoot, can't block and can't scare anyone. But she drops coins. And with Plant Food... half the lawn can retire.",
        "C'était celle qu'on obtenait quand on n'obtenait rien. Elle ne tire pas, ne bloque pas, n'effraie personne. Mais elle donne des pièces. Et avec de l'engrais... tout le jardin prend sa retraite.",
        "Sie war die, die man bekam, wenn man nichts bekam. Sie schießt nicht, hält nichts auf, erschreckt keinen. Aber sie wirft Münzen ab. Und mit Pflanzennahrung geht der halbe Garten in Rente.",
        "Era quella che usciva quando non usciva niente. Non spara, non resiste, non spaventa. Però lascia monete. E con il Concime... mezzo giardino va in pensione.",
        "Era a que saía quando não saía nada. Não atira, não aguenta, não assusta. Mas solta moedas. E com Adubo... meio jardim se aposenta."),
    "melonpult": (
        "Melonpulta vio un duelo en el Oeste y no entendió por qué los dos disparaban cosas tan pequeñas. Él tira sandías. Asunto resuelto.",
        "Melon-pult watched a duel in the Wild West and didn't understand why they shot such tiny things. He throws watermelons. Case closed.",
        "Il a vu un duel au Far West sans comprendre pourquoi ils tiraient des choses si petites. Lui, il lance des pastèques. Affaire classée.",
        "Er sah ein Duell im Wilden Westen und verstand nicht, warum man so kleine Dinger schießt. Er wirft Wassermelonen. Fall erledigt.",
        "Ha visto un duello nel West e non ha capito perché sparassero cose così piccole. Lui lancia angurie. Caso chiuso.",
        "Viu um duelo no Velho Oeste e não entendeu por que atiravam coisas tão pequenas. Ele joga melancias. Caso encerrado."),
    "wintermelon": (
        "Se compró en la furgoneta de un vecino con una olla en la cabeza. De aquello hace años, y sigue siendo la mejor inversión del barrio.",
        "Bought from a neighbor's car by someone with a pot on his head. That was years ago, and it is still the best investment on the block.",
        "Achetée dans la voiture d'un voisin coiffé d'une casserole. C'était il y a des années, et ça reste le meilleur placement du quartier.",
        "Gekauft aus dem Auto eines Nachbarn mit einem Topf auf dem Kopf. Das ist Jahre her und immer noch die beste Investition der Straße.",
        "Comprata dalla macchina di un vicino con una pentola in testa. Sono passati anni, ed è ancora il miglior investimento del quartiere.",
        "Comprada do carro de um vizinho com uma panela na cabeça. Faz anos, e ainda é o melhor investimento do bairro."),
    "twinsunflower": (
        "Una volvió con fotos de la pirámide y la otra con arena en las hojas. Dos caras, dos versiones, el doble de sol. En eso sí están de acuerdo.",
        "One came back with photos of the pyramid, the other with sand in her leaves. Two faces, two stories, twice the sun. On that they do agree.",
        "L'une a rapporté des photos de la pyramide, l'autre du sable dans les feuilles. Deux visages, deux versions, deux fois plus de soleil.",
        "Eine brachte Fotos der Pyramide mit, die andere Sand in den Blättern. Zwei Gesichter, zwei Geschichten, doppelt Sonne. Da sind sie sich einig.",
        "Una è tornata con le foto della piramide, l'altra con la sabbia nelle foglie. Due facce, due versioni, il doppio del sole.",
        "Uma voltou com fotos da pirâmide, a outra com areia nas folhas. Duas caras, duas versões, o dobro do sol."),
    "spikerock": (
        "Pinchorroca pinchó las ruedas de un carro, de una moto y de algo que flotaba y no tenía ruedas. Nadie sabe cómo. Él tampoco pregunta.",
        "Spikerock has punctured a cart, a motorbike and something that floated and had no wheels. Nobody knows how. He doesn't ask either.",
        "Il a crevé une charrette, une moto et un truc flottant qui n'avait pas de roues. Personne ne sait comment. Lui non plus.",
        "Er durchstach einen Karren, ein Motorrad und etwas Schwebendes ganz ohne Räder. Keiner weiß wie. Er fragt auch nicht.",
        "Ha bucato un carro, una moto e una cosa che galleggiava e non aveva ruote. Nessuno sa come. Nemmeno lui.",
        "Furou uma carroça, uma moto e uma coisa que flutuava e nem tinha rodas. Ninguém sabe como. Ele também não."),
    "flowerpot": (
        "La única que no hizo el viaje. Alguien tenía que quedarse a cuidar el tejado. Cuando volvieron todos, solo dijo: \"Os guardé el sitio\".",
        "The only one who didn't make the trip. Someone had to stay and mind the roof. When everybody came back, Flower Pot just said, \"I saved your spot.\"",
        "Le seul à ne pas avoir fait le voyage. Il fallait bien garder le toit. Quand tout le monde est rentré, il a juste dit : « Je vous ai gardé la place. »",
        "Der Einzige, der nicht mitgereist ist. Jemand musste ja auf das Dach aufpassen. Als alle zurückkamen, sagte er nur: „Ich hab euch den Platz freigehalten.“",
        "L'unico che non ha fatto il viaggio. Qualcuno doveva badare al tetto. Quando sono tornati tutti, ha detto solo: \"Vi ho tenuto il posto.\"",
        "O único que não fez a viagem. Alguém tinha de cuidar do telhado. Quando todos voltaram, só disse: \"Guardei o lugar de vocês.\""),
    "gatlingpea": (
        "Fue al futuro a que le ajustaran el casco y volvió con el mismo. \"Los clásicos no se tocan\", dice Guisantralladora, y suelta cuatro guisantes para que quede claro.",
        "Gatling Pea went to the future to get his helmet refitted and came back wearing the same one. \"You don't touch a classic,\" he says, and fires four peas to make his point.",
        "Il est allé dans le futur faire régler son casque et il est revenu avec le même. « On ne touche pas à un classique. » Et quatre pois pour que ce soit clair.",
        "Er war in der Zukunft, um den Helm anpassen zu lassen, und kam mit demselben zurück. „Klassiker rührt man nicht an“, sagt er und feuert zur Sicherheit vier Erbsen.",
        "È andato nel futuro a farsi sistemare l'elmetto ed è tornato con lo stesso. \"I classici non si toccano\", dice, e spara quattro piselli per chiarire.",
        "Foi ao futuro ajustar o capacete e voltou com o mesmo. \"Clássico não se mexe\", diz, e dispara quatro ervilhas para deixar claro."),
    "gloomshroom": (
        "Melancoseta echa de menos los viejos tiempos, y eso que está en ellos. Suspira en todas direcciones. No te pongas cerca cuando suspira.",
        "Gloom-shroom misses the old days, even though these are them. She sighs in every direction. Don't stand close when she sighs.",
        "Elle regrette le bon vieux temps, alors qu'elle est en plein dedans. Elle soupire dans toutes les directions. Restez loin quand elle soupire.",
        "Er vermisst die alten Zeiten, dabei steht er mittendrin. Er seufzt in alle Richtungen. Wenn er seufzt, lieber Abstand halten.",
        "Rimpiange i vecchi tempi, anche se ci sta dentro. Sospira in tutte le direzioni. Non stategli vicino quando sospira.",
        "Sente falta dos velhos tempos, mesmo estando neles. Suspira em todas as direções. Não fique perto quando suspira."),
    "cattail": (
        "Odia el agua y vive en ella. Espadaña ha visto siete mundos y sigue pensando que el mejor sitio es donde da el sol. Sus púas encuentran a cualquiera, hasta a los que se esconden.",
        "Hates water, lives in it. Cattail has seen seven worlds and still thinks the best spot is wherever the sun hits. Her spikes find anybody, even the ones who hide.",
        "Elle déteste l'eau et vit dedans. Elle a vu sept mondes, et le meilleur coin reste celui où il y a du soleil. Ses piquants trouvent tout le monde, même les cachés.",
        "Hasst Wasser und lebt darin. Sieben Welten gesehen, und der beste Platz ist immer noch der in der Sonne. Ihre Stacheln finden jeden, auch wer sich versteckt.",
        "Odia l'acqua e ci vive. Ha visto sette mondi e il posto migliore resta quello al sole. Le sue spine trovano chiunque, anche chi si nasconde.",
        "Odeia água e mora nela. Viu sete mundos e ainda acha que o melhor lugar é onde bate sol. Seus espinhos acham qualquer um, até quem se esconde."),
    "cobcannon": (
        "En aduanas le preguntaron si llevaba algo peligroso. \"Maíz\", contestó Mazorca cañón. Técnicamente era verdad. Ya no puede volver al Oeste.",
        "Customs asked if there was anything dangerous to declare. \"Corn,\" said Cob Cannon. Technically true. There is no going back to the Wild West now.",
        "À la douane, on lui a demandé s'il avait quelque chose de dangereux. « Du maïs. » Techniquement, c'était vrai. Il est interdit de séjour au Far West.",
        "Der Zoll fragte nach gefährlichen Gegenständen. „Mais“, sagte sie. Streng genommen stimmte das. In den Wilden Westen darf sie nicht mehr.",
        "Alla dogana gli hanno chiesto se avesse qualcosa di pericoloso. \"Mais\", ha risposto. Tecnicamente era vero. Nel West non può più tornare.",
        "Na alfândega perguntaram se levava algo perigoso. \"Milho\", respondeu. Tecnicamente era verdade. Ao Velho Oeste não volta mais."),
}
# What it does: (_DESCRIPTION_HEADER, _TOOLTIP, what Plant Food does or None).
CHANGED = {
    "iceshroom": (("Congela a todos los zombis del jardín durante un momento.", "Congela todo el jardín", None), ("Freezes every zombie on the lawn for a moment.", "Freezes the whole lawn", None),
                  ("Gèle un instant tous les zombies du jardin.", "Gèle tout le jardin", None), ("Friert kurz alle Zombies auf dem Rasen ein.", "Friert den ganzen Rasen ein", None),
                  ("Congela per un attimo tutti gli zombi del giardino.", "Congela tutto il giardino", None), ("Congela por um momento todos os zumbis do jardim.", "Congela o jardim inteiro", None)),
    "doomshroom": (("Destruye todo lo que haya en una zona enorme.", "Explosión enorme", None), ("Destroys everything in a huge area.", "Huge explosion", None),
                   ("Détruit tout dans une zone immense.", "Explosion énorme", None), ("Zerstört alles in einem riesigen Bereich.", "Riesige Explosion", None),
                   ("Distrugge tutto in un'area enorme.", "Esplosione enorme", None), ("Destrói tudo em uma área enorme.", "Explosão enorme", None)),
    "marigold": (("Suelta monedas de vez en cuando.", "Da monedas", "¡Lluvia de monedas!"), ("Drops coins from time to time.", "Gives coins", "It rains coins!"),
                 ("Donne des pièces de temps en temps.", "Donne des pièces", "Pluie de pièces !"), ("Wirft ab und zu Münzen ab.", "Gibt Münzen", "Es regnet Münzen!"),
                 ("Ogni tanto lascia monete.", "Dà monete", "Pioggia di monete!"), ("Solta moedas de vez em quando.", "Dá moedas", "Chuva de moedas!")),
    "flowerpot": (("Permite plantar en el tejado.", "Planta encima, en el tejado", "Crea macetas en los espacios de al lado."), ("Lets you plant on the roof.", "Plant on top, on the roof", "Makes flower pots in the spaces next to it."),
                  ("Permet de planter sur le toit.", "Plantez dessus, sur le toit", "Crée des pots dans les cases voisines."), ("Damit kannst du auf dem Dach pflanzen.", "Zum Bepflanzen auf dem Dach", "Erzeugt Blumentöpfe auf den Feldern daneben."),
                  ("Permette di piantare sul tetto.", "Pianta sopra, sul tetto", "Crea vasi negli spazi vicini."), ("Permite plantar no telhado.", "Plante em cima, no telhado", "Cria vasos nos espaços ao lado.")),
    "gatlingpea": (("Dispara cuatro guisantes seguidos.", "Cuatro guisantes a la vez", "Dispara una lluvia de guisantes."), ("Shoots four peas at a time.", "Four peas at a time", "Shoots a storm of peas."),
                   ("Tire quatre pois à la fois.", "Quatre pois à la fois", "Tire une pluie de pois."), ("Schießt vier Erbsen auf einmal.", "Vier Erbsen auf einmal", "Schießt einen Erbsenhagel."),
                   ("Spara quattro piselli alla volta.", "Quattro piselli alla volta", "Spara una pioggia di piselli."), ("Dispara quatro ervilhas de uma vez.", "Quatro ervilhas de uma vez", "Dispara uma chuva de ervilhas.")),
    "gloomshroom": (("Golpea todo lo que tiene alrededor.", "Daño a su alrededor", "Cinco segundos de golpes que llegan a medio jardín."), ("Hits everything around it.", "Damage all around", "Five seconds of blows that reach half the lawn."),
                    ("Frappe tout ce qui l'entoure.", "Dégâts tout autour", "Cinq secondes de coups sur la moitié du jardin."), ("Trifft alles rundherum.", "Schaden rundherum", "Fünf Sekunden lang Schläge über den halben Rasen."),
                    ("Colpisce tutto ciò che ha intorno.", "Danni tutto intorno", "Cinque secondi di colpi su mezzo giardino."), ("Atinge tudo ao redor.", "Dano ao redor", "Cinco segundos de golpes que alcançam meio jardim.")),
    "cattail": (("Se planta en el agua. Sus púas persiguen a cualquier zombi del jardín.", "Púas que persiguen, desde el agua", "Lanza púas en todas direcciones."),
                ("Goes in the water. Its spikes chase any zombie on the lawn.", "Homing spikes, from the water", "Throws spikes in every direction."),
                ("Se plante dans l'eau. Ses piquants poursuivent tous les zombies du jardin.", "Piquants à tête chercheuse, dans l'eau", "Lance des piquants dans toutes les directions."),
                ("Wächst im Wasser. Ihre Stacheln verfolgen jeden Zombie auf dem Rasen.", "Zielsuchende Stacheln, im Wasser", "Wirft Stacheln in alle Richtungen."),
                ("Si pianta in acqua. Le sue spine inseguono qualunque zombi del giardino.", "Spine a ricerca, dall'acqua", "Lancia spine in tutte le direzioni."),
                ("Planta-se na água. Seus espinhos perseguem qualquer zumbi do jardim.", "Espinhos teleguiados, na água", "Lança espinhos em todas as direções.")),
    "cobcannon": (("Tócala cuando esté lista y elige dónde cae la mazorca.", "Toca para lanzar una mazorca explosiva", "Lanza mazorcas por todo el jardín."), ("Tap it when it's ready and choose where the cob lands.", "Tap to launch an explosive cob", "Launches cobs all over the lawn."),
                  ("Touchez-le quand il est prêt et choisissez où tombe l'épi.", "Touchez pour lancer un épi explosif", "Lance des épis sur tout le jardin."), ("Tippe sie an, wenn sie bereit ist, und wähle das Ziel.", "Tippen für einen explosiven Kolben", "Schießt Kolben über den ganzen Rasen."),
                  ("Toccalo quando è pronto e scegli dove cade la pannocchia.", "Tocca per lanciare una pannocchia esplosiva", "Lancia pannocchie su tutto il giardino."), ("Toque quando estiver pronto e escolha onde a espiga cai.", "Toque para lançar uma espiga explosiva", "Lança espigas por todo o jardim.")),
}
# What Plant Food does here, where it isn't what PvZ 2 says.
FOOD = {
    "iceshroom": ("Congela todo el jardín el triple de tiempo, con un golpe helado que acaba con los más débiles.", "Freezes the whole lawn for three times as long, with an icy blow that finishes off the weakest.",
                  "Gèle tout le jardin trois fois plus longtemps, avec un coup glacial qui achève les plus faibles.", "Friert den ganzen Rasen dreimal so lange ein, mit einem eisigen Schlag, der die Schwächsten erledigt.",
                  "Congela tutto il giardino per il triplo del tempo, con un colpo gelido che elimina i più deboli.", "Congela todo o jardim pelo triplo do tempo, com um golpe gelado que acaba com os mais fracos."),
    "doomshroom": ("La explosión alcanza todo el jardín y hace el doble de daño.", "The explosion reaches the whole lawn and does twice the damage.", "L'explosion atteint tout le jardin et fait deux fois plus de dégâts.",
                   "Die Explosion erreicht den ganzen Rasen und richtet doppelten Schaden an.", "L'esplosione raggiunge tutto il giardino e fa il doppio dei danni.", "A explosão alcança todo o jardim e causa o dobro de dano."),
    "potatomine": ("Se arma al momento y llena de Papapums armadas las casillas de alrededor.", "Arms at once and fills the spaces around it with armed Potato Mines.",
                   "S'arme aussitôt et remplit les cases voisines de Mines patates armées.", "Wird sofort scharf und füllt die Felder ringsum mit scharfen Kartoffelminen.",
                   "Si arma subito e riempie di Tuberi esplosivi armati gli spazi intorno.", "Arma-se na hora e enche os espaços ao redor de Batataminas armadas."),
    "hypnoshroom": ("Trae un Zombistein hipnotizado que pelea por ti.", "Brings a hypnotized Gargantuar that fights for you.", "Amène un Gargantua hypnotisé qui se bat pour vous.",
                    "Holt einen hypnotisierten Gargantua, der für dich kämpft.", "Porta uno Zombi orco ipnotizzato che combatte per te.", "Traz um Zumbi Devorador hipnotizado que luta por você."),
    "repeater": ("Dispara una lluvia de guisantes y se queda como Guisantralladora.", "Shoots a storm of peas and stays as a Gatling Pea.", "Tire une pluie de pois et reste en Pisto-mitrailleuse.",
                 "Schießt einen Erbsenhagel und bleibt eine Erbsen-Gatling.", "Spara una pioggia di piselli e resta uno Sparasemi Gatling.", "Dispara uma chuva de ervilhas e fica como Metralhervilha."),
    "gatlingpea": ("Dispara una lluvia de guisantes y se queda disparando ocho a la vez.", "Shoots a storm of peas, then keeps shooting eight at a time.", "Tire une pluie de pois, puis continue à en tirer huit à la fois.",
                   "Schießt einen Erbsenhagel und danach immer acht auf einmal.", "Spara una pioggia di piselli e poi continua a spararne otto alla volta.", "Dispara uma chuva de ervilhas e continua disparando oito de uma vez."),
    "gloomshroom": ("Cinco segundos de golpes que llegan a medio jardín. Después pega más fuerte y más lejos.", "Five seconds of blows that reach half the lawn. Then it hits harder and further.",
                    "Cinq secondes de coups sur la moitié du jardin. Ensuite, elle frappe plus fort et plus loin.", "Fünf Sekunden lang Schläge über den halben Rasen. Danach trifft er härter und weiter.",
                    "Cinque secondi di colpi su mezzo giardino. Poi colpisce più forte e più lontano.", "Cinco segundos de golpes que alcançam meio jardim. Depois bate mais forte e mais longe."),
    "cobcannon": ("Lanza mazorcas por todo el jardín. Después, las suyas explotan más fuerte y en más sitio.", "Launches cobs all over the lawn. Then its own blow up harder and wider.",
                  "Lance des épis sur tout le jardin. Ensuite, les siens explosent plus fort et plus large.", "Schießt Kolben über den ganzen Rasen. Danach explodieren die eigenen stärker und weiter.",
                  "Lancia pannocchie su tutto il giardino. Poi le sue esplodono più forte e in più spazio.", "Lança espigas por todo o jardim. Depois, as suas explodem mais forte e em mais espaço."),
    "snowpea": ("Dispara una lluvia de guisantes helados. Después, muchos de los suyos congelan del todo.", "Shoots a storm of frozen peas. Then many of its own freeze solid.",
                "Tire une pluie de pois glacés. Ensuite, beaucoup des siens gèlent complètement.", "Schießt einen Hagel aus Eiserbsen. Danach frieren viele der eigenen ganz ein.",
                "Spara una pioggia di piselli ghiacciati. Poi molti dei suoi congelano del tutto.", "Dispara uma chuva de ervilhas geladas. Depois, muitas das suas congelam por completo."),
    "spikeweed": ("Arrastra a los zombis y los pincha. Después aguanta mucho más y hace más daño.", "Drags zombies in and spikes them. Then it lasts much longer and hurts more.",
                  "Attire les zombies et les pique. Ensuite, elle résiste bien plus et fait plus de dégâts.", "Zieht Zombies heran und sticht sie. Danach hält es viel mehr aus und macht mehr Schaden.",
                  "Trascina gli zombi e li punge. Poi resiste molto di più e fa più danni.", "Arrasta os zumbis e os espeta. Depois aguenta muito mais e causa mais dano."),
    "spikerock": ("Arrastra a los zombis y los pincha. Después es casi imposible de romper y hace más daño.", "Drags zombies in and spikes them. Then it is almost unbreakable and hurts more.",
                  "Attire les zombies et les pique. Ensuite, elle est presque incassable et fait plus de dégâts.", "Zieht Zombies heran und sticht sie. Danach ist es fast unzerstörbar und macht mehr Schaden.",
                  "Trascina gli zombi e li punge. Poi è quasi indistruttibile e fa più danni.", "Arrasta os zumbis e os espeta. Depois é quase inquebrável e causa mais dano."),
    "lilypad": ("Crea nenúfares al lado y da nutrientes a las plantas de los nenúfares de alrededor.", "Makes lily pads next to it and feeds the plants on the lily pads around.",
                "Crée des nénuphars à côté et nourrit les plantes des nénuphars voisins.", "Erzeugt Seerosenblätter daneben und düngt die Pflanzen auf den Blättern ringsum.",
                "Crea ninfee accanto e dà nutrimento alle piante sulle ninfee intorno.", "Cria vitórias-régias ao lado e nutre as plantas das que estão ao redor."),
    "flowerpot": ("Crea macetas al lado y da nutrientes a las plantas de las macetas de alrededor.", "Makes flower pots next to it and feeds the plants in the pots around.",
                  "Crée des pots à côté et nourrit les plantes des pots voisins.", "Erzeugt Blumentöpfe daneben und düngt die Pflanzen in den Töpfen ringsum.",
                  "Crea vasi accanto e dà nutrimento alle piante nei vasi intorno.", "Cria vasos ao lado e nutre as plantas dos vasos ao redor."),
    "chomper": ("Se come a los zombis más cercanos y da nutrientes al resto de su fila.", "Eats the nearest zombies and feeds the rest of its row.", "Mange les zombies les plus proches et nourrit le reste de sa rangée.",
                "Frisst die nächsten Zombies und düngt den Rest der Reihe.", "Mangia gli zombi più vicini e dà nutrimento al resto della fila.", "Come os zumbis mais próximos e nutre o resto da fileira."),
    "wallnut": ("Se pone una coraza muy dura y se queda con el doble de vida.", "Puts on very hard armor and keeps twice the health.", "Enfile une armure très dure et garde deux fois plus de vie.",
                "Legt eine sehr harte Rüstung an und behält doppelt so viel Leben.", "Indossa una corazza molto dura e resta con il doppio della vita.", "Veste uma couraça muito dura e fica com o dobro da vida."),
    "tallnut": ("Se pone una coraza muy dura y se queda con el doble de vida.", "Puts on very hard armor and keeps twice the health.", "Enfile une armure très dure et garde deux fois plus de vie.",
                "Legt eine sehr harte Rüstung an und behält doppelt so viel Leben.", "Indossa una corazza molto dura e resta con il doppio della vita.", "Veste uma couraça muito dura e fica com o dobro da vida."),
    "pumpkin": ("Se vuelve dura como el hierro: coraza enorme y el triple de vida para siempre.", "Turns as hard as iron: huge armor and three times the health for good.",
                "Devient dure comme le fer : armure énorme et trois fois plus de vie pour toujours.", "Wird hart wie Eisen: riesige Rüstung und für immer dreimal so viel Leben.",
                "Diventa dura come il ferro: corazza enorme e il triplo della vita per sempre.", "Fica dura como ferro: couraça enorme e o triplo da vida para sempre."),
    "torchwood": ("Enciende un fuego que triplica el daño de los guisantes y su tronco se queda durísimo.", "Lights a fire that triples the damage of peas, and its trunk stays rock hard.",
                  "Allume un feu qui triple les dégâts des pois, et son tronc reste dur comme la pierre.", "Entfacht ein Feuer, das den Schaden der Erbsen verdreifacht, und ihr Stamm bleibt steinhart.",
                  "Accende un fuoco che triplica i danni dei piselli e il suo tronco resta durissimo.", "Acende um fogo que triplica o dano das ervilhas, e seu tronco fica duríssimo."),
    "squash": ("Aplasta a cinco zombis, uno detrás de otro.", "Squashes five zombies, one after another.", "Écrase cinq zombies, l'un après l'autre.",
               "Zerquetscht fünf Zombies, einen nach dem anderen.", "Schiaccia cinque zombi, uno dopo l'altro.", "Esmaga cinco zumbis, um atrás do outro."),
    "tanglekelp": ("Hunde a muchos zombis del agua y saca uno hipnotizado que pelea por ti.", "Drags many zombies underwater and sends one back hypnotized to fight for you.",
                   "Entraîne beaucoup de zombies sous l'eau et en renvoie un hypnotisé qui se bat pour vous.", "Zieht viele Zombies unter Wasser und schickt einen hypnotisiert zurück, der für dich kämpft.",
                   "Trascina sott'acqua molti zombi e ne rimanda uno ipnotizzato che combatte per te.", "Arrasta muitos zumbis para o fundo e devolve um hipnotizado que luta por você."),
    "puffshroom": ("Dispara una ráfaga de esporas. Después llega más lejos, pega el doble y ya no desaparece.", "Shoots a burst of spores. Then it reaches further, hits twice as hard and never fades.",
                   "Tire une rafale de spores. Ensuite, il va plus loin, frappe deux fois plus fort et ne disparaît plus.", "Schießt eine Salve Sporen. Danach reicht er weiter, trifft doppelt so hart und verschwindet nicht mehr.",
                   "Spara una raffica di spore. Poi arriva più lontano, colpisce il doppio e non sparisce più.", "Dispara uma rajada de esporos. Depois alcança mais longe, bate o dobro e não some mais."),
    "seashroom": ("Al darle nutriente, una marea empuja hacia atrás a los zombis del agua y dispara una ráfaga que cruza el agua. Después llega el doble de lejos, pega más y ya no desaparece.", "When fed, a tide pushes the zombies in the water back and it shoots a burst across the water. Then it reaches twice as far, hits harder and never fades.",
                  "Quand on lui donne de l'engrais, une marée repousse les zombies de l'eau et il tire une rafale qui traverse l'eau. Ensuite, il va deux fois plus loin, frappe plus fort et ne disparaît plus.", "Mit Pflanzennahrung drückt eine Flut die Zombies im Wasser zurück, und er schießt eine Salve übers Wasser. Danach reicht er doppelt so weit, trifft härter und verschwindet nicht mehr.",
                  "Con il concime, una marea spinge indietro gli zombi nell'acqua e spara una raffica che attraversa l'acqua. Poi arriva al doppio della distanza, colpisce di più e non sparisce più.", "Com adubo, uma maré empurra para trás os zumbis na água e dispara uma rajada que cruza a água. Depois alcança o dobro, bate mais e não some mais."),
    "magnetshroom": ("Se lleva el metal de todo el jardín y lo lanza. Después llega más lejos y termina antes.", "Takes the metal of the whole lawn and throws it. Then it reaches further and is ready sooner.",
                     "Prend le métal de tout le jardin et le lance. Ensuite, il va plus loin et finit plus vite.", "Nimmt alles Metall vom Rasen und wirft es. Danach reicht er weiter und ist schneller fertig.",
                     "Prende il metallo di tutto il giardino e lo lancia. Poi arriva più lontano e finisce prima.", "Pega o metal do jardim inteiro e o arremessa. Depois alcança mais longe e termina antes."),
    "kernelpult": ("Mantequilla para todos. Después lanza el doble, y la mitad es mantequilla.", "Butter for everyone. Then it throws twice as much, and half of it is butter.",
                   "Du beurre pour tout le monde. Ensuite, il lance deux fois plus, dont la moitié de beurre.", "Butter für alle. Danach wirft er doppelt so viel, und die Hälfte ist Butter.",
                   "Burro per tutti. Poi lancia il doppio, e metà è burro.", "Manteiga para todos. Depois lança o dobro, e metade é manteiga."),
}
SAME = ("_DESCRIPTION_HEADER", "_TOOLTIP", "_DESCRIPTION_PLANTFOOD", "_PLANTFOOD")


def words(language: str, present: dict[str, str], like: dict[str, str], zombies: dict[str, str]) -> dict[str, str]:
    """present: the game's texts. like: plant -> the PvZ 2 plant whose rules it has. zombies: ours -> the one it behaves like."""
    n, out = LANGUAGES.index(language), {}
    label = present["PEASHOOTER_DESCRIPTION_PLANTFOOD"].split("{STAT}")[0] + "{STAT}"
    for kind, lines in FLAVOR.items():
        name = f"CLASSIC_{kind.upper()}"
        out[f"{name}_DESCRIPTION"] = "{FLAVOR}" + lines[n]
        for end in SAME:
            text = present.get(f"{like.get(kind, kind).upper()}{end}")
            if text:
                out[name + end] = text
        if kind in CHANGED:
            header, tip, food = CHANGED[kind][n]
            out |= {f"{name}_DESCRIPTION_HEADER": header, f"{name}_TOOLTIP": tip}
            if food:
                out |= {f"{name}_DESCRIPTION_PLANTFOOD": label + food, f"{name}_PLANTFOOD": food}
        if kind in FOOD:
            out |= {f"{name}_DESCRIPTION_PLANTFOOD": label + FOOD[kind][n], f"{name}_PLANTFOOD": FOOD[kind][n]}
    for name, other in zombies.items():
        for end in ("_DESCRIPTION", "_DESCRIPTION_HEADER"):
            text = present.get(f"ZOMBIE_{other.upper()}{end}")
            if text:
                out[f"ZOMBIE_{name.upper()}{end}"] = text
    return out
