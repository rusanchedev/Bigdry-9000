// Convertidor externo de Zigbee2MQTT para el deshumidificador BigDry 9000 (placa propia ESP32-C6).
// Escrito para Zigbee2MQTT 2.6.2 / zigbee-herdsman-converters 25.35.1 (20 de diciembre de 2026).
// Instalación: ver LEEME.md de esta carpeta.
//
// El firmware de la placa (placa_c6/main/zigbee_ha.c) se anuncia como fabricante "BigDry",
// modelo "BigDry9000", y usa en el endpoint 1:
//   - On/Off (encendido), Analog Output (humedad objetivo, 30–80 %),
//     Temperature Measurement y Relative Humidity Measurement (estándar).
//   - Un cluster propio 0xFD42 sin código de fabricante, con los números de abajo.
// Si se cambia un número aquí, hay que cambiarlo también en zigbee_ha.c.

import {Zcl} from 'zigbee-herdsman';
import * as m from 'zigbee-herdsman-converters/lib/modernExtend';

const CLUSTER = 'bigdryDeshumidificador';
const CADA_HORA = {min: 'MIN', max: '1_HOUR', change: 1};

export default {
    zigbeeModel: ['BigDry9000'],
    model: 'BigDry9000',
    vendor: 'BigDry',
    description: 'Deshumidificador BigDry 9000 (placa de control propia)',
    extend: [
        m.deviceAddCustomCluster(CLUSTER, {
            ID: 0xfd42,
            attributes: {
                estado: {ID: 0x0000, type: Zcl.DataType.ENUM8},
                fallos: {ID: 0x0001, type: Zcl.DataType.BITMAP8},
                modo: {ID: 0x0002, type: Zcl.DataType.ENUM8},
                ventilador: {ID: 0x0003, type: Zcl.DataType.ENUM8},
                nivel: {ID: 0x0004, type: Zcl.DataType.UINT8},
                espera: {ID: 0x0005, type: Zcl.DataType.UINT16},
                lleno: {ID: 0x0006, type: Zcl.DataType.BOOLEAN},
            },
            commands: {},
            commandsResponse: {},
        }),

        // Encendido general (las protecciones las sigue imponiendo la placa).
        m.onOff({powerOnBehavior: false}),

        // Humedad objetivo: la placa la limita a 30–80 %.
        m.numeric({
            name: 'humedad_objetivo',
            label: 'Humedad objetivo',
            description: 'Humedad a la que se para el compresor',
            cluster: 'genAnalogOutput',
            attribute: 'presentValue',
            unit: '%',
            valueMin: 30,
            valueMax: 80,
            valueStep: 1,
            access: 'ALL',
            reporting: CADA_HORA,
        }),

        // Temperatura y humedad del SHT40 de la placa.
        m.temperature(),
        m.humidity(),

        m.enumLookup({
            name: 'estado',
            label: 'Estado',
            description: 'Qué está haciendo el aparato',
            cluster: CLUSTER,
            attribute: 'estado',
            lookup: {
                apagado: 0,
                humedad_alcanzada: 1,
                espera_de_seguridad: 2,
                deshumidificando: 3,
                desescarche: 4,
                deposito_lleno: 5,
                fallo: 6,
            },
            access: 'STATE_GET',
            reporting: CADA_HORA,
        }),
        m.binary({
            name: 'deposito_lleno',
            label: 'Depósito lleno',
            description: 'El depósito está lleno o se ha quitado',
            cluster: CLUSTER,
            attribute: 'lleno',
            valueOn: [true, 1],
            valueOff: [false, 0],
            access: 'STATE_GET',
            reporting: CADA_HORA,
        }),
        m.enumLookup({
            name: 'modo',
            label: 'Modo',
            description: 'Normal (según la humedad objetivo) o Ropa (secado continuo)',
            cluster: CLUSTER,
            attribute: 'modo',
            lookup: {auto: 0, ropa: 1},
            access: 'ALL',
            reporting: CADA_HORA,
        }),
        m.enumLookup({
            name: 'ventilador',
            label: 'Ventilador',
            description: 'Velocidad del ventilador',
            cluster: CLUSTER,
            attribute: 'ventilador',
            lookup: {baja: 0, alta: 1},
            access: 'ALL',
            reporting: CADA_HORA,
        }),
        m.numeric({
            name: 'nivel_deposito',
            label: 'Nivel del depósito',
            description: 'Nivel medido por el sensor de ultrasonidos (255 = sin sensor o sin dato)',
            cluster: CLUSTER,
            attribute: 'nivel',
            unit: '%',
            access: 'STATE_GET',
            reporting: {min: 'MIN', max: '1_HOUR', change: 5},
        }),
        m.numeric({
            name: 'espera_compresor',
            label: 'Espera del compresor',
            description: 'Segundos que faltan para que el compresor pueda arrancar (protección de 3 min)',
            cluster: CLUSTER,
            attribute: 'espera',
            unit: 's',
            access: 'STATE_GET',
            entityCategory: 'diagnostic',
            reporting: {min: 'MIN', max: '1_HOUR', change: 10},
        }),
        m.numeric({
            name: 'fallos',
            label: 'Fallos (código)',
            description: '1 = sensor, 2 = depósito, 4 = demasiado calor, 8 = demasiado frío (se suman)',
            cluster: CLUSTER,
            attribute: 'fallos',
            access: 'STATE_GET',
            entityCategory: 'diagnostic',
            reporting: CADA_HORA,
        }),
    ],
};
