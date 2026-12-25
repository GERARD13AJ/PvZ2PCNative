"""The words of LOS ORÍGENES in the six languages the game ships.

{} in a name is the world's. Every language needs all of them: a missing one shows its
name on screen, and without Crazy Dave's lines the endless zone never deals its cards.
"""
from __future__ import annotations

NAMES = ("WORLD_NAME_{}", "WORLD_PREVIEW_{}_TITLE", "WORLD_PREVIEW_DESCRIPTION_{}", "WORLD_PREVIEW_{}_UNLOCK_DESCRIPTION", "WORLD_PREVIEW_TEASER_{}",
         "{}_LEVEL_NAME", "PLAYERS_TRIP_TO_{}", "AWARD_SCREEN_WORLDKEY_{}_TITLE", "AWARD_SCREEN_WORLDKEY_{}", "AWARD_SCREEN_WORLDTROPHY_{}_TITLE",
         "AWARD_SCREEN_WORLDTROPHY_{}", "{}_DANGER_ROOM_NAME", "DANGER_ROOM_{}_LEVEL_NAME", "DANGER_ROOM_{}_TITLE_WELCOME", "ADVICE_DANGER_ROOM_{}_UNLOCKED",
         "NARRATIVE_DANGER_ROOM_INTRO_{}_1", "NARRATIVE_DANGER_ROOM_INTRO_{}_2")
DAVE = ("{NPC_ENTER:crazydave}{SAY}", "{PLAYFUL}")
WORDS = {
    "es-es": ("Los orígenes", "Los orígenes",
              "Algo se ha roto en el tiempo. Al otro lado está tu casa... la primera. Las plantas de siempre, los zombis de siempre y el jardín donde empezó todo.",
              "???", "¡32 días en el primer jardín!\n¡Las plantas y los zombis del primer juego!\n¡Supervivencia: Infinita!",
              "Los orígenes - Día {LEVEL_NUMBER}", "¡Tu viaje a los orígenes!", "Llave de los orígenes", "Obtuviste acceso a los orígenes.",
              "Trofeo de los orígenes", "¡Has vuelto a donde empezó todo!", "Supervivencia: Infinita", "Supervivencia: Infinita - Nivel {LEVEL_NUMBER}",
              "¡Te damos la bienvenida a Supervivencia: Infinita!", "¡Ya disponible Supervivencia: Infinita!",
              "¡Hola, vecino! ¡Bienvenido a Supervivencia: Infinita!", "¡Es la piscina de siempre, con los zombis de siempre... pero no se acaban NUNCA!"),
    "en-us": ("The Origins", "The Origins",
              "Something broke in time. Your house is on the other side... the first one. The same old plants, the same old zombies and the lawn where it all began.",
              "???", "32 days on the first lawn!\nThe first game's plants and zombies!\nSurvival: Endless!",
              "The Origins - Day {LEVEL_NUMBER}", "Your Trip to the Origins!", "Key to the Origins", "You have secured access to the origins.",
              "Trophy of the Origins", "You are back where it all began!", "Survival: Endless", "Survival: Endless - Level {LEVEL_NUMBER}",
              "Welcome to Survival: Endless!", "Survival: Endless is now available!",
              "Howdy, neighbor! Welcome to Survival: Endless!", "It's the same old pool with the same old zombies... but they NEVER run out!"),
    "fr-fr": ("Les origines", "Les origines",
              "Quelque chose s'est brisé dans le temps. De l'autre côté, il y a votre maison... la première. Les mêmes plantes, les mêmes zombies et le jardin où tout a commencé.",
              "???", "32 jours dans le premier jardin !\nLes plantes et les zombies du premier jeu !\nSurvie : Infini !",
              "Les origines - Jour {LEVEL_NUMBER}", "Votre voyage vers les origines !", "Clé des origines", "Vous avez sécurisé l'accès aux origines.",
              "Trophée des origines", "Vous voilà revenu là où tout a commencé !", "Survie : Infini", "Survie : Infini - Niveau {LEVEL_NUMBER}",
              "Bienvenue dans Survie : Infini !", "Survie : Infini est maintenant disponible !",
              "Salut, l'ami ! Bienvenue dans Survie : Infini !", "C'est la même piscine, avec les mêmes zombies... mais il en arrive TOUJOURS !"),
    "de-de": ("Die Ursprünge", "Die Ursprünge",
              "Etwas in der Zeit ist zerbrochen. Auf der anderen Seite steht dein Haus... das erste. Dieselben Pflanzen, dieselben Zombies und der Rasen, auf dem alles begann.",
              "???", "32 Tage auf dem ersten Rasen!\nDie Pflanzen und Zombies des ersten Spiels!\nÜberleben: Endlos!",
              "Die Ursprünge – Tag {LEVEL_NUMBER}", "Deine Reise zu den Ursprüngen!", "Schlüssel zu den Ursprüngen", "Du hast Zugang zu den Ursprüngen erhalten.",
              "Trophäe der Ursprünge", "Du bist zurück, wo alles begann!", "Überleben: Endlos", "Überleben: Endlos – Level {LEVEL_NUMBER}",
              "Willkommen bei Überleben: Endlos!", "Überleben: Endlos ist jetzt verfügbar!",
              "Hey Nachbar! Willkommen bei Überleben: Endlos!", "Derselbe alte Pool, dieselben alten Zombies... aber sie hören NIE auf!"),
    "it-it": ("Le origini", "Le origini",
              "Qualcosa si è rotto nel tempo. Dall'altra parte c'è casa tua... la prima. Le piante di sempre, gli zombi di sempre e il giardino dove tutto è iniziato.",
              "???", "32 giorni nel primo giardino!\nLe piante e gli zombi del primo gioco!\nSopravvivenza: Infinita!",
              "Le origini - Giorno {LEVEL_NUMBER}", "Il tuo viaggio alle origini!", "Chiave delle origini", "Hai ottenuto l'accesso alle origini.",
              "Trofeo delle origini", "Sei tornato dove tutto è iniziato!", "Sopravvivenza: Infinita", "Sopravvivenza: Infinita - Livello {LEVEL_NUMBER}",
              "Ti diamo il benvenuto in Sopravvivenza: Infinita!", "Sopravvivenza: Infinita è ora disponibile!",
              "Come butta, vicino?! Benvenuto in Sopravvivenza: Infinita!", "È la piscina di sempre, con gli zombi di sempre... ma non finiscono MAI!"),
    "pt-br": ("As Origens", "As Origens",
              "Algo se quebrou no tempo. Do outro lado está a sua casa... a primeira. As plantas de sempre, os zumbis de sempre e o jardim onde tudo começou.",
              "???", "32 dias no primeiro jardim!\nAs plantas e os zumbis do primeiro jogo!\nSobrevivência: Infinita!",
              "As Origens - Dia {LEVEL_NUMBER}", "Sua viagem às origens!", "Chave das Origens", "Você garantiu o acesso às origens.",
              "Troféu das Origens", "Você voltou para onde tudo começou!", "Sobrevivência: Infinita", "Sobrevivência: Infinita - Fase {LEVEL_NUMBER}",
              "Estas são as boas-vindas à Sobrevivência: Infinita!", "A Sobrevivência: Infinita está disponível!",
              "Olá, vizinho! Esta é a Sobrevivência: Infinita!", "É a piscina de sempre, com os zumbis de sempre... mas eles NUNCA acabam!"),
}
# The game has a name for all of the cast but these five; the rest take the one of the zombie they behave like.
DOOR = {"es-es": "Zombi con puerta mosquitera", "en-us": "Screen Door Zombie", "fr-fr": "Zombie porte-grillagée", "de-de": "Fliegengitter-Zombie",
        "it-it": "Zombi con zanzariera", "pt-br": "Zumbi com Porta de Tela"}
FOOTBALL = {"es-es": "Zombi de fútbol", "en-us": "Football Zombie", "fr-fr": "Zombie footballeur", "de-de": "Football-Zombie", "it-it": "Zombi giocatore di football",
            "pt-br": "Zumbi Jogador de Futebol Americano"}

DANCER = {"es-es": "Zombi bailón", "en-us": "Dancing Zombie", "fr-fr": "Zombie danseur", "de-de": "Tanz-Zombie", "it-it": "Zombi ballerino",
          "pt-br": "Zumbi dançarino"}
BACKUPDANCER = {"es-es": "Zombi extra", "en-us": "Backup Dancer", "fr-fr": "Zombie remplaçant", "de-de": "Ersatz-Tänzer", "it-it": "Zombi di riserva",
               "pt-br": "Zumbi reserva"}

ZOMBOT = {"es-es": "Zombot del Dr. Zomboss", "en-us": "Dr. Zomboss's Zombot", "fr-fr": "Zombot du Dr Zomboss", "de-de": "Dr. Zomboss' Zombot",
          "it-it": "Zombot del Dr. Zomboss", "pt-br": "Zombot do Dr. Zomboss"}

# Plants of the first game that PvZ 2 never had.
PLANTS = {"flowerpot": {"es-es": "Maceta", "en-us": "Flower Pot", "fr-fr": "Pot de fleurs", "de-de": "Blumentopf", "it-it": "Vaso di fiori", "pt-br": "Vaso"},
    "gatlingpea": {"es-es": "Guisantralladora", "en-us": "Gatling Pea", "fr-fr": "Pisto-mitrailleuse", "de-de": "Erbsen-Gatling", "it-it": "Sparasemi Gatling", "pt-br": "Metralhervilha"},
    "gloomshroom": {"es-es": "Melancoseta", "en-us": "Gloom-shroom", "fr-fr": "Champignon mélancolique", "de-de": "Trübsalspilz", "it-it": "Fungo malinconico", "pt-br": "Cogumelo Melancólico"},
    "cattail": {"es-es": "Espadaña", "en-us": "Cattail", "fr-fr": "Queue-de-chat", "de-de": "Rohrkatze", "it-it": "Codagatta", "pt-br": "Rabo-de-Gato"},
    "cobcannon": {"es-es": "Mazorca cañón", "en-us": "Cob Cannon", "fr-fr": "Canon épi", "de-de": "Maiskanone", "it-it": "Cannone pannocchia", "pt-br": "Canhão de Milho"}}
NEEDS_POT = {"es-es": "¡Primero planta una maceta!", "en-us": "Plant a flower pot first!", "fr-fr": "Plantez d'abord un pot de fleurs !",
             "de-de": "Pflanze zuerst einen Blumentopf!", "it-it": "Pianta prima un vaso di fiori!", "pt-br": "Plante um vaso primeiro!"}


def words(language: str, world: str, days: int) -> dict[str, str]:
    lines = list(WORDS[language])
    if len(lines) != len(NAMES):
        raise ValueError(f"{language}: {len(lines)} texts of {len(NAMES)}")
    lines[-2:] = [d + line for d, line in zip(DAVE, lines[-2:])]
    return {n.replace("{}", world.upper()): t for n, t in zip(NAMES, lines)} | {f"WORLD_PREVIEW_{world.upper()}_HIGHLIGHT_COUNT": str(days)}
