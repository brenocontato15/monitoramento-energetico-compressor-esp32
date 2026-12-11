#include <WiFi.h>
#include <WebServer.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <DHT.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <SPI.h>
#include <SD.h>

// Protótipos
void handleRoot();
void handleDados();
void handleSetEnsaio();
void handleToggle();
void handleDownloadLeituras();
void handleDownloadCiclos();
void handleLimpar();
void inicializarArquivosSD();
void processarLeituraTC(unsigned long tempoAtual);
void tratarAlternanciaEstado(unsigned long tempoAtual, bool compressorLigado);
double lerCorrenteTC();

// --- Credenciais Wi-Fi (Modo AP) ---
const char* ssid = "ESP32_Compressor";
const char* password = "ALTERAR_SENHA_AP";

// --- Pinos ---
#define PIN_TC       34  // Pino analógico do Transdutor de Corrente TC (30A/1V)
#define PIN_OLED_SDA 21
#define PIN_OLED_SCL 22
#define PIN_DHT      4
#define PIN_DS18B20  15
#define PIN_SD_CS    5

// --- Objetos ---
Adafruit_SSD1306 display(128, 64, &Wire, -1);
DHT dht(PIN_DHT, DHT11);
OneWire oneWire(PIN_DS18B20);
DallasTemperature ds18b20(&oneWire);
WebServer server(80);

// --- Estrutura dos 4 Ensaios Experimentais (DeltaP constante = 2,5 bar) ---
struct Ensaio { float Pc; float Pa; float DeltaP; };
const int TOTAL_ENSAIOS = 4;
const Ensaio matriz[TOTAL_ENSAIOS] = {
  {4.0, 6.5, 2.5}, // Ensaio 1: 4,0 a 6,5 bar
  {4.5, 7.0, 2.5}, // Ensaio 2: 4,5 a 7,0 bar
  {5.0, 7.5, 2.5}, // Ensaio 3: 5,0 a 7,5 bar
  {6.9, 9.4, 2.5}  // Ensaio 4: 6,9 a 9,4 bar
};
int ensaioAtual = 1;

// --- Máquina de Estados ---
enum EstadoBancada { STANDBY, CARGA, ALIVIO };
EstadoBancada estadoAtual = STANDBY;

// --- Variáveis Globais de Tempo e Estado ---
unsigned long tempoInicioEstado = 0;
unsigned long tempoCargaTotal = 0;
unsigned long tempoAlivioTotal = 0;
unsigned long duracaoCargaAtual = 0, duracaoAlivioAtual = 0;
unsigned int totalCiclos = 1; 

// Variáveis Web e Diagnóstico
double Irms_Web = 0.0;
float tempAmb_Web = 0, umidAmb_Web = 0, tempVaso_Web = 0;
bool falhaDHT = false, falhaDS18B20 = false, falhaSD = false, falhaOLED = false;

// Limiar de corrente em Amperes ajustado para 4.0 A
const double LIMIAR_CORRENTE_LIGADO = 4.0; 

String fmt(float val, int dec = 1) {
  if (isnan(val) || val <= -100.0) return "--";
  String str = String(val, dec);
  str.replace('.', ',');
  return str;
}

// --- Dashboard Web ---
const char index_html[] PROGMEM = R"=====(
<!DOCTYPE html>
<html lang="pt-BR">
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0">
  <title>Bancada Compressor</title>
  <style>
    * { box-sizing: border-box; }
    body { font-family: 'Segoe UI', sans-serif; background: #121212; color: #e0e0e0; margin: 0; padding: 15px; text-align: center; }
    .card { background: #1e1e1e; padding: 20px; margin: 0 auto; max-width: 500px; border-radius: 12px; border: 1px solid #333; }
    h2 { color: #007BFF; font-size: 1.2em; border-bottom: 1px solid #333; padding-bottom: 10px; margin-top: 0; }
    .status-container { background: #2a2a2a; padding: 10px; border-radius: 8px; border-left: 4px solid #17a2b8; text-align: left; margin-bottom: 15px; font-size: 0.9em; }
    #status_sys { font-weight: bold; }
    .grid-container { display: grid; grid-template-columns: 1fr 1fr; gap: 10px; margin-bottom: 15px; }
    .metric-box { background: #2a2a2a; padding: 10px; border-radius: 8px; border-left: 4px solid #007BFF; text-align: left; }
    .full-width { grid-column: span 2; }
    .metric-box label { font-size: 0.75em; color: #aaa; display: block; text-transform: uppercase; margin-bottom: 4px; }
    .metric-box strong { font-size: 1.1em; color: #fff; }
    select { width: 100%; padding: 8px; background: #333; color: white; border: 1px solid #555; border-radius: 4px; font-size: 1em; }
    .btn-group { display: flex; flex-direction: column; gap: 10px; align-items: center; }
    .btn { width: 100%; max-width: 500px; padding: 14px; color: white; text-decoration: none; border-radius: 8px; font-weight: bold; border: none; cursor: pointer; font-size: 1em; }
    .btn-action { background: #28a745; margin-bottom: 15px; font-size: 1.1em; }
    .btn-blue { background: #007BFF; }
    .btn-red { background: #dc3545; }
  </style>
  <script>
    setInterval(function() {
      fetch('/dados').then(r => r.json()).then(data => {
        let statusEl = document.getElementById("status_sys");
        statusEl.innerText = data.status;
        statusEl.style.color = (data.status === "OK") ? "#28a745" : "#dc3545";

        document.getElementById("estado").innerText = data.estado;
        document.getElementById("ciclos").innerText = data.ciclos + " / 8";
        document.getElementById("tempo_carga").innerText = data.tempoCarga + " s (" + data.taxaCarga + "%)";
        document.getElementById("tempo_alivio").innerText = data.tempoAlivio + " s (" + data.taxaAlivio + "%)";
        document.getElementById("delta_p").innerText = data.deltaP + " bar";
        
        let sel = document.getElementById("ensaioSelect");
        if (document.activeElement !== sel) sel.value = data.ensaio;
      });
    }, 1000);

    function mudarEnsaio(val) { fetch('/setEnsaio?id=' + val, { method: 'POST' }); }
    function toggleCompressor() { fetch('/toggle', { method: 'POST' }); }

    function limparDados() {
      if (confirm("ATENÇÃO: Deseja apagar todos os dados do cartão SD e iniciar um novo teste?")) {
        fetch('/limpar', { method: 'POST' }).then(() => location.reload());
      }
    }
  </script>
</head>
<body>
  <h2>Ensaio de Desempenho</h2>
  <div class="card">
    <button onclick="toggleCompressor()" class="btn btn-action">🔄 Alternar Estado Manual (Web)</button>
    
    <div class="status-container">
      Diagnóstico: <span id="status_sys">Conectando...</span>
    </div>

    <div class="grid-container">
      <div class="metric-box full-width">
        <label>Patamar de Pressão do Ensaio</label>
        <select id="ensaioSelect" onchange="mudarEnsaio(this.value)">
          <option value="1">Ensaio 1: 4,0 a 6,5 bar (ΔP = 2,5 bar)</option>
          <option value="2">Ensaio 2: 4,5 a 7,0 bar (ΔP = 2,5 bar)</option>
          <option value="3">Ensaio 3: 5,0 a 7,5 bar (ΔP = 2,5 bar)</option>
          <option value="4">Ensaio 4: 6,9 a 9,4 bar (ΔP = 2,5 bar)</option>
        </select>
      </div>
      <div class="metric-box"><label>Estado</label><strong id="estado">--</strong></div>
      <div class="metric-box"><label>Ciclo / Repetições</label><strong id="ciclos">-- / 8</strong></div>
      <div class="metric-box"><label>Carga Total (%Tc)</label><strong id="tempo_carga">--</strong></div>
      <div class="metric-box"><label>Alívio Total (%Ta)</label><strong id="tempo_alivio">--</strong></div>
      <div class="metric-box full-width"><label>ΔP Atual</label><strong id="delta_p">--</strong></div>
    </div>
  </div>
  <br>
  <div class="btn-group">
    <a href="/leituras.csv" class="btn btn-blue">Baixar Leituras (CSV)</a>
    <a href="/ciclos.csv" class="btn btn-blue">Baixar Ciclos (CSV)</a>
    <button onclick="limparDados()" class="btn btn-red">🗑️ Apagar Dados do Cartão / Novo Teste</button>
  </div>
</body>
</html>
)=====";

void handleRoot() { server.send(200, "text/html", index_html); }

void handleDados() {
  String statusMsg = "OK";
  if (falhaSD) statusMsg = "FALHA CARTAO SD";
  else if (falhaDHT && falhaDS18B20) statusMsg = "FALHA MULTIPLA (SENSORES)";
  else if (falhaDHT) statusMsg = "FALHA SENSOR AMBIENTE";
  else if (falhaDS18B20) statusMsg = "FALHA SENSOR VASO";

  unsigned long tAtual = millis();
  unsigned long tcAtual = tempoCargaTotal;
  unsigned long taAtual = tempoAlivioTotal;
  
  if (estadoAtual != STANDBY) {
    unsigned long decorrido = (tAtual - tempoInicioEstado) / 1000;
    if (estadoAtual == CARGA) tcAtual += decorrido;
    else if (estadoAtual == ALIVIO) taAtual += decorrido;
  }

  unsigned long total = tcAtual + taAtual;
  float pctCarga = (total > 0) ? ((float)tcAtual / total) * 100.0 : 0.0;
  float pctAlivio = (total > 0) ? ((float)taAtual / total) * 100.0 : 0.0;

  String txtEstado = (estadoAtual == STANDBY) ? "AGUARDANDO INICIO" : (estadoAtual == CARGA ? "LIGADO (CARGA)" : "DESLIGADO (ALIVIO)");

  char json[400];
  snprintf(json, sizeof(json),
    "{\"status\":\"%s\",\"ensaio\":%d,\"deltaP\":\"%.1f\",\"estado\":\"%s\",\"ciclos\":%u,\"tempoCarga\":%lu,\"tempoAlivio\":%lu,\"taxaCarga\":\"%.1f\",\"taxaAlivio\":\"%.1f\"}",
    statusMsg.c_str(), ensaioAtual, matriz[ensaioAtual-1].DeltaP, txtEstado.c_str(), totalCiclos, tcAtual, taAtual, pctCarga, pctAlivio);
  server.send(200, "application/json", json);
}

void handleSetEnsaio() {
  if (server.hasArg("id")) {
    int id = server.arg("id").toInt();
    if (id >= 1 && id <= TOTAL_ENSAIOS) ensaioAtual = id;
  }
  server.send(200, "text/plain", "OK");
}

void handleToggle() {
  bool estaLigado = (Irms_Web > LIMIAR_CORRENTE_LIGADO);
  tratarAlternanciaEstado(millis(), !estaLigado);
  server.send(200, "text/plain", "Alternado");
}

void handleDownloadLeituras() {
  if (falhaSD) return server.send(500, "text/plain", "Erro no SD");
  File f = SD.open("/leituras.csv", FILE_READ);
  if (!f) return server.send(404, "text/plain", "Arquivo nao encontrado");
  server.streamFile(f, "text/csv"); 
  f.close();
}

void handleDownloadCiclos() {
  if (falhaSD) return server.send(500, "text/plain", "Erro no SD");
  File f = SD.open("/ciclos.csv", FILE_READ);
  if (!f) return server.send(404, "text/plain", "Arquivo nao encontrado");
  server.streamFile(f, "text/csv"); 
  f.close();
}

void inicializarArquivosSD() {
  SD.remove("/leituras.csv"); 
  SD.remove("/ciclos.csv");

  File fL = SD.open("/leituras.csv", FILE_WRITE);
  if (fL) { 
    fL.println("Tempo_s;Corrente_A;Temp_Amb_C;Umid_Amb_%;Temp_Vaso_C;Estado;Ensaio;DeltaP_bar;Ciclo"); 
    fL.close(); 
  }
  
  File fC = SD.open("/ciclos.csv", FILE_WRITE);
  if (fC) { 
    fC.println("Ensaio;DeltaP_bar;Ciclo;Tempo_de_transicao_TC_para_TA_s;Duracao_Carga_s;Duracao_Alivio_s;Tempo_Total_s"); 
    fC.close(); 
  }
}

void handleLimpar() {
  inicializarArquivosSD();

  // Restaura para o estado zero oficial 
  estadoAtual = STANDBY;
  totalCiclos = 1; 
  tempoCargaTotal = 0; 
  tempoAlivioTotal = 0; 
  tempoInicioEstado = millis();
  Irms_Web = 0.0;
  server.send(200, "text/plain", "OK");
}

// Leitura do Transdutor de Corrente TC no Pino D34 com Filtro e Offset Dinâmico
double lerCorrenteTC() {
  const int amostras = 400; // Cobre ~2,4 ciclos da rede elétrica de 60 Hz (40 ms)
  long somaLeituras = 0;
  
  // 1. Estimação dinâmica do offset DC (ponto médio de referência)
  for (int i = 0; i < amostras; i++) {
    somaLeituras += analogRead(PIN_TC);
    delayMicroseconds(100);
  }
  double mediaADC = (double)somaLeituras / amostras;
  double offsetTensao = (mediaADC / 4095.0) * 3.3;

  // 2. Cálculo do valor eficaz (RMS) após remoção do offset DC
  double somaQuadrados = 0;
  for (int i = 0; i < amostras; i++) {
    int leitura = analogRead(PIN_TC);
    double tensao = (leitura / 4095.0) * 3.3 - offsetTensao; 
    somaQuadrados += tensao * tensao;
    delayMicroseconds(100);
  }
  
  double tensaoRMS = sqrt(somaQuadrados / amostras);
  // Transdutor SCT-013-030 (30 A / 1 V) -> fator de escala de 30 A/V
  double correnteRMS = tensaoRMS * 30.0; 

  // 3. Filtro de Banda Morta (Deadband) para supressão de ruído em repouso
  if (correnteRMS < 0.6) {
    correnteRMS = 0.0;
  }

  return correnteRMS;
}

void processarLeituraTC(unsigned long tempoAtual) {
  Irms_Web = lerCorrenteTC();
  bool motorLigado = (Irms_Web > LIMIAR_CORRENTE_LIGADO);

  // Transições de Estado orientadas pela Corrente do TC
  if (estadoAtual == STANDBY && motorLigado) {
    tratarAlternanciaEstado(tempoAtual, true);
  } else if (estadoAtual == CARGA && !motorLigado) {
    tratarAlternanciaEstado(tempoAtual, false);
  } else if (estadoAtual == ALIVIO && motorLigado) {
    tratarAlternanciaEstado(tempoAtual, true);
  }
}

void tratarAlternanciaEstado(unsigned long tempoAtual, bool compressorLigado) {
  if (estadoAtual == STANDBY && compressorLigado) {
    estadoAtual = CARGA;
    tempoInicioEstado = tempoAtual; 
    return;
  }

  unsigned long duracaoFase = (tempoAtual - tempoInicioEstado) / 1000;

  if (estadoAtual == CARGA && !compressorLigado) {
    duracaoCargaAtual = duracaoFase; 
    tempoCargaTotal += duracaoFase;
    estadoAtual = ALIVIO;
    tempoInicioEstado = tempoAtual; 
  } 
  else if (estadoAtual == ALIVIO && compressorLigado) {
    duracaoAlivioAtual = duracaoFase;
    tempoAlivioTotal += duracaoFase; 
    
    if (!falhaSD) {
      File fC = SD.open("/ciclos.csv", FILE_APPEND);
      if (fC) {
        fC.print(ensaioAtual); fC.print(";");
        fC.print(fmt(matriz[ensaioAtual-1].DeltaP, 1)); fC.print(";");
        fC.print(totalCiclos); fC.print(";"); 
        fC.print(fmt(tempoInicioEstado / 1000.0, 1)); fC.print(";"); 
        fC.print(duracaoCargaAtual); fC.print(";");
        fC.print(duracaoAlivioAtual); fC.print(";");
        fC.println(duracaoCargaAtual + duracaoAlivioAtual);
        fC.close();
      }
    }
    
    totalCiclos++; 
    estadoAtual = CARGA;
    tempoInicioEstado = tempoAtual; 
  }
}

void setup() {
  Serial.begin(115200); 
  
  pinMode(PIN_TC, INPUT);
  
  Wire.begin(PIN_OLED_SDA, PIN_OLED_SCL);
  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println(F("Aviso: OLED nao encontrado."));
    falhaOLED = true;
  } else {
    display.clearDisplay(); 
    display.setTextColor(WHITE); 
    display.setTextSize(1);
  }
  
  WiFi.mode(WIFI_AP); 
  WiFi.softAP(ssid, password);
  
  dht.begin(); 
  ds18b20.begin(); 
  ds18b20.setWaitForConversion(false);
  
  SPI.begin(18, 19, 23, 5);

  if (!SD.begin(PIN_SD_CS)) {
    falhaSD = true;
    Serial.println(F("Erro: SD nao inicializado."));
  } else {
    if (!SD.exists("/leituras.csv")) {
      inicializarArquivosSD();
    }
  }

  server.on("/", handleRoot);
  server.on("/dados", handleDados);
  server.on("/setEnsaio", HTTP_POST, handleSetEnsaio);
  server.on("/toggle", HTTP_POST, handleToggle);
  server.on("/leituras.csv", handleDownloadLeituras);
  server.on("/ciclos.csv", handleDownloadCiclos);
  server.on("/limpar", HTTP_POST, handleLimpar);
  server.begin();

  tempoInicioEstado = millis(); 
  ds18b20.requestTemperatures();
}

void loop() {
  server.handleClient();
  unsigned long tempoAtual = millis();
  
  processarLeituraTC(tempoAtual);

  // Display OLED (atualização a cada 250 ms)
  static unsigned long ultimaAtual = 0;
  if (!falhaOLED && (tempoAtual - ultimaAtual >= 250)) {
    ultimaAtual = tempoAtual;
    display.clearDisplay();
    
    display.setCursor(0, 0);
    display.print("Ens:"); display.print(ensaioAtual); 
    display.print(" | Cic:"); display.print(totalCiclos); 
    display.print(" | "); 
    display.print(estadoAtual == STANDBY ? "STB" : (estadoAtual == CARGA ? "CAR" : "ALI"));
    
    display.setCursor(0, 15); 
    display.print("DP: "); display.print(matriz[ensaioAtual-1].DeltaP, 1); display.print(" bar | ");
    display.print(Irms_Web, 1); display.print(" A");
    
    display.setCursor(0, 30); display.print("Amb: "); display.print(tempAmb_Web, 1); display.print("C | "); display.print(umidAmb_Web, 0); display.print("%");
    display.setCursor(0, 42); display.print("Vaso: "); display.print(tempVaso_Web, 1); display.print(" C");
    display.setCursor(0, 54); display.print("TC: "); display.print(tempoCargaTotal); display.print("s | TA: "); display.print(tempoAlivioTotal); display.print("s");
    display.display();
  }

  // Transdutores térmicos e termodinâmicos (leitura a cada 2 s)
  static unsigned long ul = 0;
  if (tempoAtual - ul >= 2000) {
    ul = tempoAtual;
    umidAmb_Web = dht.readHumidity(); 
    tempAmb_Web = dht.readTemperature();
    falhaDHT = (isnan(umidAmb_Web) || isnan(tempAmb_Web));
    
    tempVaso_Web = ds18b20.getTempCByIndex(0);
    falhaDS18B20 = (tempVaso_Web <= -100.0);
    ds18b20.requestTemperatures();
  }

  // Registro contínuo no cartão microSD (ciclo de 3 s)
  static unsigned long ud = 0;
  if (tempoAtual - ud >= 3000) {
    ud = tempoAtual;
    if (!falhaSD) {
      File f = SD.open("/leituras.csv", FILE_APPEND);
      if (f) {
        String txtCsvEstado = (estadoAtual == STANDBY) ? "STANDBY" : (estadoAtual == CARGA ? "CARGA" : "ALIVIO");

        f.print(fmt(tempoAtual / 1000.0, 1)); f.print(";"); 
        f.print(fmt(Irms_Web, 1)); f.print(";"); 
        f.print(fmt(tempAmb_Web, 1)); f.print(";"); 
        f.print(fmt(umidAmb_Web, 0)); f.print(";");
        f.print(fmt(tempVaso_Web, 1)); f.print(";"); 
        f.print(txtCsvEstado); f.print(";");
        f.print(ensaioAtual); f.print(";");
        f.print(fmt(matriz[ensaioAtual-1].DeltaP, 1)); f.print(";"); 
        f.println(totalCiclos);
        f.close();
      } else {
        falhaSD = true;
      }
    }
  }
}
