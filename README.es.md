# RithmGen: guía en español

Generador de ritmos de batería (**MIDI FX**) para Movy en la Ableton Move. Le das a Play y crea un ritmo en uno de sus 32 estilos, o le das tu bombo y tu caja y construye el resto de la batería alrededor.

Genera notas, no sonido: necesita un kit de batería después, en la misma pista. English version: [README.md](README.md).

| Página 1 | Página 2 |
|---|---|
| <img src="docs/img/page1.png" width="380"> | <img src="docs/img/page2.png" width="380"> |

## Para empezar

1. Carga un kit de batería en una pista de Movy y elige RithmGen como MIDI FX.
2. Dale a Play. El ritmo empieza solo.
3. Elige un **Style** y ajusta **Layers** (cuántos sonidos) y **Density** (cuántos golpes).
4. Cuando haya sonado al menos un compás entero, pulsa **Capture**. Los últimos 1, 2 o 4 compases quedan en el clip y RithmGen se apaga solo, para que nada suene doble. Para generar otro, pon **Play** en On (página 2).

## Follow: tu bombo y tu caja

1. Pon un bombo y una caja en el clip, con los pasos o con los pads.
2. Pon **Follow** en On (página 2) y dale a Play.
3. El primer compás es solo tuyo. El resto entra en el segundo. Si paras y vuelves a dar a Play, entra desde tu primer golpe.

- Tu bombo y tu caja no se tocan nunca, ni con Density al máximo.
- El sub 808 va con tu bombo, las palmas con los golpes principales de tu caja, el hi-hat abierto esquiva el bombo, y los toms y la percusión van a los huecos.
- La caja es la nota 38. Si no la usas, cuenta como caja lo que toques en 37, 39 o 40, porque algunos kits la tienen ahí.
- Cualquier otro sonido que toques también es tuyo: RithmGen deja libre ese pad.
- Un clip vacío se queda en silencio. Si saltas a uno sin parar, el ritmo anterior puede durar un compás más.
- Reconoce clips de 1, 2 o 4 compases. En uno de 1 compás, un cambio se sigue en el compás siguiente; en los más largos, cuando ese compás vuelve a sonar.
- Si pones bombo pero no caja, no añade caja.
- Los 16 pasos muestran tu clip. Style, Density, Variation, Layers y Repeat solo actúan sobre lo que añade RithmGen.

## Mandos

### Página 1

| Mando | Nombre | Qué hace |
|---|---|---|
| DENS | Density | Por debajo de 50 quita golpes, primero los débiles; por encima, añade |
| VAR | Variation | En 0 repite siempre el mismo compás. Más alto: otras figuras, rellenos de toms cada cuatro compases y crash |
| STYL | Style | 32 estilos. Cada uno trae su Density, Variation, Triplet y Layers, que luego puedes mover |
| LAYR | Layers | De 1 a 16: cuántos sonidos tocan, en el orden del estilo |
| REP | Repeat | Beat Repeat: Off, en el 50% de los compases o en el 100% |
| RATE | Rate | Tamaño del trozo que se repite: 1/4, 1/8, 1/8T, 1/16, 1/16T |
| GATE | Gate | Cuánto dura la repetición: 1/2, 1, 2 o 4 tiempos. En Live no cuenta |
| POS | Position | Dónde cae: Start, Mid, End, Random o **Live** |

Con Position en **Live**, al subir Repeat se repite al momento lo que acaba de sonar, hasta que lo pones en Off.

### Página 2

| Control | Nombre | Qué hace |
|---|---|---|
| NEW | Regen | Un ritmo nuevo del mismo estilo. Necesita Variation por encima de 0 |
| SWAP | Swap | El mismo ritmo con otros sonidos del kit. El bombo y el sub no cambian |
| DCY | Decay | Cuánto se suaviza cada repetición |
| TRIP | Triplet mix | Tresillos en hi-hats, shaker y pandereta |
| PLAY | Play | Enciende o apaga el generador. Capture lo apaga |
| FLLW | Follow | Construye la batería alrededor de tu bombo y tu caja |

Los mandos actúan sobre todo el ritmo, no sobre un pad. Los cambios se oyen desde el compás siguiente.

## Estilos

La lista completa, con el tempo sugerido, está en el [README en inglés](README.md#styles). RithmGen nunca cambia el tempo de la Move.

## Pads

Los 16 sonidos usan las notas 36 a 51, los 16 pads de los kits de fábrica. Tu kit puede tener otro sonido en alguno.

| | | | |
|---|---|---|---|
| 48 Cencerro | 49 Crash | 50 Pandereta | 51 Ride |
| 44 Shaker | 45 Tom medio | 46 Hi-hat abierto | 47 Tom agudo |
| 40 Woodblock | 41 Sub 808 | 42 Hi-hat cerrado | 43 Tom grave |
| 36 Bombo | 37 Aro | 38 Caja | 39 Palmas |

Cada sonido tiene su color. Un pad brillante toca en este compás y uno atenuado descansa. Con Play en Off o Follow en On, los pasos muestran tu clip y los pads se iluminan cuando suenan.

## Si algo no va

| Qué pasa | Por qué |
|---|---|
| No suena nada | Play está en Off (Capture lo apaga), o Follow está en On y el clip no tiene bombo ni caja |
| Un clip nuevo ya suena | RithmGen lo genera en directo. Pon Play en Off, o Follow en On |
| Todo suena doble | El clip ya tiene el ritmo capturado y Play está en On |
| Regen no cambia nada | Variation está en 0 |
| Capture no encuentra nada | Necesita al menos un compás entero |
| No se nota una actualización | Apaga la Move del todo y vuelve a encenderla |
