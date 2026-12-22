# Radio FM Vintage con Arduino UNO, TEA5767 y OLED

Este es un simple proyecto de electronica que combina un receptor de radio FM moderno con la estetica de una radio antigua impresa en 3D. La idea es que cualquier persona, incluso sin experiencia previa en circuitos o programacion, pueda entender que hace cada parte y animarse a armarlo.

## De que trata este proyecto

En pocas palabras, este proyecto toma la señal de radio FM del aire usando un modulo electronico pequeno (TEA5767), la controla con un microcontrolador (Arduino UNO) y muestra la frecuencia y dial en una pantallita (OLED). Todo eso se guarda dentro de una carcasa impresa en 3D con perillas y rejilla de aire retro

[![Ver video: RadioRETRO con Arduino, TEA5767 y OLED](https://img.youtube.com/vi/Tv6pgREZCTg/maxresdefault.jpg)](http://www.youtube.com/watch?v=Tv6pgREZCTg)

***Enlace directo al video:*** http://www.youtube.com/watch?v=Tv6pgREZCT

**No requiere conocimientos avanzados para empezar a comprenderlo:**

- ***Arduino UNO***: es el cerebro. Lee cuando giras o apretas el control y le dice al modulo de radio que cambie de emisora.
- ***Modulo TEA5767***: es el oido. Sintoniza las emisoras FM y entrega el audio estereo.
- ***Pantalla OLED I2C (SSD1306)***: es el tablero. Dibuja el dial y los numeros de frecuencia de forma nitida.
- ***Encoder rotativo (KY-040)***: es la perilla de sintonia. Permite recorrer el dial paso a paso.
- ***Control de volumen (potenciometro doble de 10K + resistencias de 2K2)***: regula el nivel de audio que va hacia un amplificador antes de sonar por el parlante.
- ***Carcasa impresa en 3D***: le da cuerpo, proteccion y presencia de radio de epoca.

## Como se conectan las piezas (sin vueltas)

La comunicacion entre el Arduino, el modulo FM y la pantalla se hace por un bus llamado I2C (básicamente dos cables de datos, SDA y SCL, mas alimentacion y masa). El audio sale del TEA5767 y pasa por el stage de volumen hacia el amplificador.

- Alimentacion y masa compartidas entre placa, modulo y pantalla.
- Bus I2C (SDA / SCL) conectado al TEA5767 y al OLED.
- Señales del encoder rotativo hacia pines digitales del Arduino.
- Salida de audio estereo hacia potenciometro doble de 10K, resistencias de 2K2 y entrada de amplificador.

<img width="1380" height="968" alt="diagrama" src="https://github.com/user-attachments/assets/3271eb07-9b1e-4fc2-9649-8b8b733c0a16" />

## Impresion 3D y montaje

El conjunto esta pensado para imprimirse por piezas (cuerpo principal, tapa, frente, rejilla decorativa y perillas) y ensamblar la electronica en su interior.

- Revisa tolerancias de encastre en el frente y en el hueco del OLED antes de pegar o fijar.
- Deja margen de cableado para no tirar de las soldaduras al cerrar la caja.
- Si usas antena telescopica o cable auxiliar, verifica que no choque con la tapa trasera.




