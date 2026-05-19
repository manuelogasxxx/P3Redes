#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>

BLEServer *pServer = NULL;
BLECharacteristic * pTxCharacteristic;
bool deviceConnected = false;
bool oldDeviceConnected = false;

// UUIDs estándar para emular UART sobre BLE (Nordic UART Service)
#define SERVICE_UUID           "6E400001-B5A3-F393-E0A9-E50E24DCCA9E"
#define CHARACTERISTIC_UUID_RX "6E400002-B5A3-F393-E0A9-E50E24DCCA9E"
#define CHARACTERISTIC_UUID_TX "6E400003-B5A3-F393-E0A9-E50E24DCCA9E"

unsigned long tiempoAnterior = 0;
int bytesRecibidos = 0;
int bytesEnviados = 0;

unsigned long tiempoPing = 0;
bool esperandoPong = false;

int ultimoPaquete = -1;
int paquetesPerdidos = 0;

// Callbacks para gestionar la conexión del cliente
class MyServerCallbacks: public BLEServerCallbacks {
    void onConnect(BLEServer* pServer) {
      deviceConnected = true;
    };
    void onDisconnect(BLEServer* pServer) {
      deviceConnected = false;
    }
};

// Callbacks para procesar los datos que envía el celular (RX)
class MyCallbacks: public BLECharacteristicCallbacks {
    void onWrite(BLECharacteristic *pCharacteristic) {
      String rxValue = pCharacteristic->getValue();

      if (rxValue.length() > 0) {
        String mensaje = rxValue;
        mensaje.trim(); 

        bytesRecibidos += mensaje.length() + 1;

        // A. PRUEBA DE LATENCIA
        if (mensaje == "PING") {
          tiempoPing = millis();
          esperandoPong = true;
          String resp = "Envía PONG para calcular...\n";
          pTxCharacteristic->setValue(resp.c_str());
          pTxCharacteristic->notify();
          bytesEnviados += resp.length();
        } 
        else if (mensaje == "PONG" && esperandoPong) {
          unsigned long rtt = millis() - tiempoPing;
          float latencia = rtt / 2.0;
          String msgLat = "Latencia: " + String(latencia) + " ms (RTT: " + String(rtt) + " ms)\n";
          pTxCharacteristic->setValue(msgLat.c_str());
          pTxCharacteristic->notify();
          bytesEnviados += msgLat.length();
          esperandoPong = false;
        }
        // B. RESET DE CONTADORES
        else if (mensaje == "RESET") {
          paquetesPerdidos = 0;
          ultimoPaquete = -1;
          String resp = "Contadores reiniciados.\n";
          pTxCharacteristic->setValue(resp.c_str());
          pTxCharacteristic->notify();
          bytesEnviados += resp.length();
        }
        // C. PRUEBA DE PÉRDIDA DE PAQUETES
        else if (mensaje.toInt() > 0 || mensaje == "0") {
          int paqueteActual = mensaje.toInt();
          if (ultimoPaquete != -1) {
            if (paqueteActual > ultimoPaquete + 1) {
              paquetesPerdidos += (paqueteActual - ultimoPaquete - 1);
            }
          }
          ultimoPaquete = paqueteActual;
        }
      }
    }
};

void setup() {
  Serial.begin(115200);

  BLEDevice::init("ESP32_Diagnostico_BLE");
  
  pServer = BLEDevice::createServer();
  pServer->setCallbacks(new MyServerCallbacks());

  BLEService *pService = pServer->createService(SERVICE_UUID);

  pTxCharacteristic = pService->createCharacteristic(
                    CHARACTERISTIC_UUID_TX,
                    BLECharacteristic::PROPERTY_NOTIFY
                  );
  pTxCharacteristic->addDescriptor(new BLE2902());

  BLECharacteristic * pRxCharacteristic = pService->createCharacteristic(
                       CHARACTERISTIC_UUID_RX,
                      BLECharacteristic::PROPERTY_WRITE
                    );
  pRxCharacteristic->setCallbacks(new MyCallbacks());

  pService->start();
  pServer->getAdvertising()->start();
  Serial.println("Esperando conexion BLE...");
}

void loop() {

  if (deviceConnected) {
    unsigned long tiempoActual = millis();
    
    if (tiempoActual - tiempoAnterior >= 1000) {
      if (bytesRecibidos > 0 || bytesEnviados > 0 || paquetesPerdidos > 0) {
        String reporte = "\n--- REPORTE BLE ---\n";
        reporte += "Tx: " + String(bytesEnviados) + " B/s\n";
        reporte += "Rx: " + String(bytesRecibidos) + " B/s\n";
        reporte += "Perdidos: " + String(paquetesPerdidos) + "\n";
        reporte += "-------------------\n";

        pTxCharacteristic->setValue(reporte.c_str());
        pTxCharacteristic->notify();
        bytesEnviados += reporte.length();

        bytesRecibidos = 0;
        bytesEnviados = 0;
      }
      tiempoAnterior = tiempoActual;
    }
  }

  if (!deviceConnected && oldDeviceConnected) {
      delay(500); 
      pServer->startAdvertising(); 
      Serial.println("Re-iniciando advertising (Publicidad BLE)");
      oldDeviceConnected = deviceConnected;
  }
  
  if (deviceConnected && !oldDeviceConnected) {
      oldDeviceConnected = deviceConnected;
  }
}