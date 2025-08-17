/******************************************************************************
                                   Datalloger ESP32
                                         
                             Modificado em Maio de 2024
           por Michel Galvão - https://micsg.com.br | +55 (44) 99148-8625
                              
                    Sistemas MicSG | Automação, Sistemas, Softwares.
                             https://sistemas.micsg.com.br/

******************************************************************************/
// Inclusão de Bibliotecas
#include <ESPAsyncWebServer.h>  // Instale a partir de: https://github.com/me-no-dev/ESPAsyncWebServer/
#include <WiFi.h>
#include <WiFiAP.h>
#include <ESPmDNS.h>
#include <AsyncTCP.h>  //  Biblioteca com dependência de ESPAsyncWebServer. Se instação não for automática, instale a partir de: https://github.com/me-no-dev/AsyncTCP
#include <ArduinoOTA.h>
//#include "Sys_Variables.h"
//#include "CSS.h"
#include <SD.h>
#include <SPI.h>
#include "FS.h"
#include <Wire.h>
#include "RTClib.h"  // Instale a partir de: https://github.com/adafruit/RTClib/
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>
#include <LittleFS.h>
#include "esp_task_wdt.h"

// Configuração do AP WiFi - Lidas a partir da LittleFS
String preSsid;
String senhaWifi;
String ssid;

// Constantes para auxilio na leitura de arquivo de armazenamento dos dados dos usuários
const int posicaoId = 0;
const int posicaoUser = 1;
const int posicaoNome = 2;
const int posicaoTelefone = 3;
const int posicaoPass = 4;
const int posicaoTipo = 5;
const int posicaoDataInscricao = 6;

// Variável para pausar a execução de outras tarefas durante uma conexão cliente/servidor
bool pausarGravacao = false;

//------------------DEFINICOES--------------------//
const char* servername = "MONITOR_CO_dB";  // Set your server's logical name here e.g. if 'myserver' then address is http://MONITOR_CO_dB.local/

RTC_DS3231 myRTC;
Adafruit_MPU6050 mpu;

AsyncWebServer server(80);

const int qtdMaxCookiesArmazenados = 20;                // Definindo a quantidade máxima de usuários que podem estar logados. É diferente da quantidade de usuários que podem conectar ao ESP32 ao mesmo tempo
struct Auth {                                           // Criando uma estrutura chamada "Auth" para armazenar informações de autenticação
  String cookie[qtdMaxCookiesArmazenados];              // Armazena os cookies de autenticação
  int idDoUser[qtdMaxCookiesArmazenados];               // Armazena os nomes de usuário
  unsigned long timeOfLogin[qtdMaxCookiesArmazenados];  // Armazena a data e hora de login de cada usuário
} auth;

struct DataUser {
  int id;
  String username;
  String nome;
  String telefone;
  String senha;
  int tipo;
  String dataInscricao;
};

String placaCarro;

bool espProgramadoReiniciar = false;

// Definindo constantes para cada categoria de usuário
#define userCoordenador 0
#define userComum 1
#define userInicial 2  // Categoria que o coordenador se enquadra ao iniciar o sistema pela primeira vez

////rede senha////
//----------------- variaveis tempo--------------- //
int hora;
int minuto;
int segundo;
int dia;
int mes;
int ano;
String DATA;
String HORA;
const unsigned long TEMPO_MINIMO = 30 * 60 * 1000;
unsigned long tempoInicioPressionamento = 0;
unsigned long tempoInicioParado = 0;

////////////////////////////////////

int m2 = 0;
int m3 = 1;
bool wifi_on_off = false;
bool SD_present = false;
bool carroParado = false;
unsigned long tempoInicio = 0;
const int sampleWindow = 50;  // Sample window width in mS (50 mS = 20Hz)
unsigned int sample;
///////////////////////////////////
//VARIAVEIS CO////
//#define _R0 0.025
float valorCO = 0.0;
float valorRs = 0.0;
float valorRsRL = 0.0;
float _COEF_A0 = 100.0;
float _COEF_A1 = -1.513;
float _LOAD_RES = 10.0;
float voltage = 0.0;
float _CALIBRATION_CONSTANT = 5.0;
int CALIBRATION_SECONDS = 15;
float v_in = 3.3;
int R0;
///////////////////////////////////
//inputs & outputs//
int readseet = 32;
int C3Pin = 33;
int dBPin = 34;
int COpin = 35;
#define SD_CS_pin 5
///////////////////////////////////
//VARIAVEIS C3//
//#define _R0 0.025
float valorc3 = 0.0;
float valorRsc3 = 0.0;
float valorRsRLc3 = 0.0;
float _COEF_A0c3 = 100.0;
float _COEF_A1c3 = -1.513;
float _LOAD_RESc3 = 10.0;
float voltagec3 = 0.0;
float _CALIBRATION_CONSTANTc3 = 5.0;
int CALIBRATION_SECONDSc3 = 15;
float v_inc3 = 3.3;
int R0c3;
//~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
// variaveis sdcard //
String dados = "";
String valor_co = "";
String valor_db = "";
String valor_c3 = "";
//~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
bool rtcPerdeuAHora = false;

float mapfloat(float x, float in_min, float in_max, float out_min, float out_max) {
  return (x - in_min) * (out_max - out_min) / (in_max - in_min) + out_min;
}

// Funções de Callback de Eventos no WiFi
void WiFiStationConnected(WiFiEvent_t event, WiFiEventInfo_t info) {
  Serial.println("Uma estação se conectou ao WiFi do ESP32.");
}
void WiFiStationIpOk(WiFiEvent_t event, WiFiEventInfo_t info) {
  Serial.println("Uma estação que tinha se conectado ao WiFi do ESP32 recebeu um endereço IP.");
}
void WiFiStationDisconnected(WiFiEvent_t event, WiFiEventInfo_t info) {
  Serial.println("Uma estação se desconectou do WiFi do ESP32.");
}

void setup(void) {

  Serial.begin(115200);
  Serial.println("Começando Sketch...");
  delay(1000);

  // Wathdog para reduzir reinicios por excesso de uso de CPU
  esp_task_wdt_init(60000, true); // 60000: 60 segundos
  esp_task_wdt_add(NULL);

  if (!myRTC.begin()) { // Tenta iniciar o RTC, se nã oder certo, reinicia o ESP32
    Serial.println("O RTC não está ok. Verifique o hardware e tente novamente. Reiniciando em 5 segundos...");
    delay(5000);
    ESP.restart();
  }
  delay(100);

  if (myRTC.lostPower()) { // Verifica se o RTC perdeu o horário por falta de energia da bateria
    rtcPerdeuAHora = true;
  }

  if (!LittleFS.begin(true)) { // Inicia o sistema de arquivos LittleFS
    Serial.println("Ocorreu um erro ao montar o sistema de arquivos LittleFS. Sistema impedido de continuar");
    delay(3000);
    ESP.restart();
  }
  delay(200);

  //LittleFS.remove("/users/0.csv");  // se houver qualquer alteração nas credenciais iniciais do sistema, retirar as barras de comentários desta linha e executar uma vez o sketch alterado. após, inseri-las novamente

  /*Criação de arquivos e pastas necessárias para  o funcionamento do sistema: */
  int qtdUsers = 0;
  File root = LittleFS.open("/users"); // Armazena dados dos usuários
  if (!root) {
    Serial.print("Creating Dir: ");
    LittleFS.mkdir("/users");
    root = LittleFS.open("/users");
  }

  File file = root.openNextFile();
  while (file) {
    if (!file.isDirectory()) {
      qtdUsers++;
    }
    file = root.openNextFile();
  }

  if (qtdUsers == 0) {
    Serial.println("0 arquivos encontrados. Criando um user padrão...");
    file = LittleFS.open("/users/0.csv", FILE_WRITE);
    if (!file) {
      Serial.println("- não foi possível abrir o arquivo para gravação. Reiniciando o ESP32 em 5 segundos...");
      delay(5000);
      ESP.restart();
    }
    file.println("ID;USERNAME;NOME;TELEFONE;SENHA;TIPO;DATA_INSCRICAO");
    file.print("0");
    file.print(";");
    file.print("admin");
    file.print(";");
    file.print("Administrador Inicial");
    file.print(";");
    file.print("-");
    file.print(";");
    file.print("admin456789");
    file.print(";");
    file.print(userInicial);
    file.print(";");
    file.print("-/-/-");
    file.println(";");
    file.close();
    setIndiceUsers(0);
  }

  if (!LittleFS.exists("/placaCarro.txt")) {
    File file = LittleFS.open("/placaCarro.txt", FILE_WRITE); // Armazena dado da placa de carro
    if (!file) {
      Serial.println("- failed to open file for writing");
      return;
    }
    file.print("PLACA");
    file.close();
  }

  if (!LittleFS.exists("/senhaWiFi.txt")) {
    File file = LittleFS.open("/senhaWiFi.txt", FILE_WRITE); // Armazena dado da senha do WiFi ESP32
    if (!file) {
      Serial.println("- failed to open file for writing");
      return;
    }
    file.print("123456789");
    file.close();
  }

  if (!LittleFS.exists("/preSsid.txt")) {
    File file = LittleFS.open("/preSsid.txt", FILE_WRITE); // Armazena dado do prefixo do SSID do WiFi ESP32
    if (!file) {
      Serial.println("- failed to open file for writing");
      return;
    }
    file.print("Logger_dB_CO_");
    file.close();
  }

  if (!LittleFS.exists("/indiceUsers.txt")) {
    File file = LittleFS.open("/indiceUsers.txt", FILE_WRITE); // Armazena o indice atual dos IDs dos usuários (simulando um banco de dados)
    if (!file) {
      Serial.println("- failed to open file for writing");
      return;
    }
    file.print("0");
    file.close();
  }

  if (!LittleFS.exists("/log-atividades.csv")) {
    File file = LittleFS.open("/log-atividades.csv", FILE_WRITE); // Armazena os logs de atividades
    if (!file) {
      Serial.println("- failed to open file for writing");
      return;
    }
    file.println("HORARIO;EVENTO;USUARIO;DETALHES;TIPO");
    file.close();
  }


  placaCarro = getPlacaCarro();
  senhaWifi = getSenhaWifi();
  preSsid = getPreSsidWifi();

  Serial.print("Iniciando WiFi com SSID ");


  ssid = preSsid;
  ssid += placaCarro;

  Serial.print(ssid);
  /* Serial.print(" e SENHA ");
  Serial.println(senhaWifi);   */
  Serial.println();
  

   if (senhaWifi == "") {
    if (!WiFi.softAP(ssid.c_str())) {
      Serial.println("Falha na criação do Soft AP sem senha. Reiniciando em 5 segundos...");
      delay(5000);
      ESP.restart();
    }
  } else {
    if (!WiFi.softAP(ssid.c_str(), senhaWifi.c_str())) {
      Serial.println("Falha na criação do Soft AP com senha. Reiniciando em 5 segundos...");
      delay(5000);
      ESP.restart();
    }
  }
  delay(100);

  WiFi.onEvent(WiFiStationConnected, ARDUINO_EVENT_WIFI_AP_STACONNECTED);
  WiFi.onEvent(WiFiStationDisconnected, ARDUINO_EVENT_WIFI_AP_STADISCONNECTED);
  WiFi.onEvent(WiFiStationIpOk, ARDUINO_EVENT_WIFI_AP_STAIPASSIGNED);


  //~~~~~~~~~~~~~~~~~~~~~~~~~~~~
  Serial.println("Conectando ...");
  Serial.println("\Conectado com SSID " + WiFi.softAPSSID() + " usando endereço IP " + WiFi.softAPIP().toString());  // Report which SSID and IP is in use
  delay(100);

  Serial.println("Iniciando ArduinoOTA...");
  ////~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
  ArduinoOTA.setHostname("esp32");
  ArduinoOTA
    .onStart([]() {
      String type;
      if (ArduinoOTA.getCommand() == U_FLASH)
        type = "sketch";
      else  // U_SPIFFS
        type = "filesystem";
      Serial.println("Start updating " + type);
    })
    .onEnd([]() {
      Serial.println("\nEnd");
    })
    .onProgress([](unsigned int progress, unsigned int total) {
      Serial.printf("Progress: %u%%\r", (progress / (total / 100)));
    })
    .onError([](ota_error_t error) {
      Serial.printf("Error[%u]: ", error);
      if (error == OTA_AUTH_ERROR) Serial.println("Auth Failed");
      else if (error == OTA_BEGIN_ERROR) Serial.println("Begin Failed");
      else if (error == OTA_CONNECT_ERROR) Serial.println("Connect Failed");
      else if (error == OTA_RECEIVE_ERROR) Serial.println("Receive Failed");
      else if (error == OTA_END_ERROR) Serial.println("End Failed");
    });

  ArduinoOTA.begin();
  
  Serial.println("Ready~OTA");

  Serial.print("Configurando mDNS com nome ");
  Serial.print(servername);  // http://MONITOR_CO_dB.local/
  Serial.print(": ");
  if (!MDNS.begin(servername)) {
    Serial.print("Error setting up ");
    Serial.print(servername);
    Serial.print("  as hostname. ");
    delay(3000);
    ESP.restart();
  } else {
    Serial.println("OK");
  }

  configurarAssetsWebServer();


  // REDIRECIONAMENTO INICIAL
  server.on("/", HTTP_GET, [](AsyncWebServerRequest* request) {
    request->redirect("/dados-datalloger.html");
  });

  server.on("/meu-perfil.html", HTTP_GET, [](AsyncWebServerRequest* request) {
    pausarGravacao = true;
    Serial.println("[PAGE] /meu-perfil.html");

    String cookies = "";
    if (request->hasHeader("Cookie")) {
      AsyncWebHeader* h = request->getHeader("Cookie");
      cookies = h->value().c_str();
    }

    String cookieKey = getValorChaveFromCookie(cookies, "key");


    // Obtém o ID do usuário correspondente à chave do cookie (se houver)
    int idUser = getIdByCookieKey(cookieKey);
    /* Serial.print("idUser by cookie: ");
    Serial.println(idUser); */

    if (idUser != -1) {
      request->send(LittleFS, "/meu-perfil.html", String(), false, [cookies](const String& var) -> String {
        return processor(var, cookies);
      });

    } else {
      request->redirect("/login.html");
    }
    pausarGravacao = false;
  });

  //PÁGINAS HTML
  server.on("/login.html", HTTP_GET, [](AsyncWebServerRequest* request) {
    pausarGravacao = true;
    Serial.println("[PAGE] /login.html");
    String cookies = "";
    if (request->hasHeader("Cookie")) {
      AsyncWebHeader* h = request->getHeader("Cookie");
      cookies = h->value().c_str();
    }

    String cookieKey = getValorChaveFromCookie(cookies, "key");

    // Obtém o ID do usuário correspondente à chave do cookie (se houver)
    int idUser = getIdByCookieKey(cookieKey);
    /* Serial.print("idUser by cookie: ");
    Serial.println(idUser); */


    if (idUser != -1) {
      DataUser data = getDataUser(idUser);

      if (data.tipo == userInicial) {
        request->redirect("/meu-perfil.html");
      } else {
        request->redirect("/dados-datalloger.html");
      }
    } else {
      request->send(LittleFS, "/login.html", String(), false, [cookies](const String& var) -> String {
        return processor(var, cookies);
      });
    }
    pausarGravacao = false;
  });

  server.on("/dados-datalloger.html", HTTP_GET, [](AsyncWebServerRequest* request) {
    pausarGravacao = true;
    Serial.println("[PAGE] /dados-datalloger.html");
    String cookies = "";
    if (request->hasHeader("Cookie")) {
      AsyncWebHeader* h = request->getHeader("Cookie");
      cookies = h->value().c_str();
    }

    String cookieKey = getValorChaveFromCookie(cookies, "key");

    // Obtém o ID do usuário correspondente à chave do cookie (se houver)
    int idUser = getIdByCookieKey(cookieKey);
    /* Serial.print("idUser by cookie: ");
    Serial.println(idUser); */

    if (idUser != -1 && getDataUser(idUser).tipo != userInicial) {
      request->send(LittleFS, "/dados-datalloger.html", String(), false, [cookies](const String& var) -> String {
        return processor(var, cookies);
      });
    } else {
      request->redirect("/login.html");
    }
    pausarGravacao = false;
  });

  server.on("/Data_logger_dB_CO.csv", HTTP_GET, [](AsyncWebServerRequest* request) {
    pausarGravacao = true;
    Serial.println("[PAGE] /file-datalloger.csv");
    String cookieKey = "";
    if (request->hasHeader("Cookie")) {
      AsyncWebHeader* h = request->getHeader("Cookie");
      String cookies = h->value().c_str();
      int keyIndex = cookies.indexOf("key=");
      if (keyIndex != -1) {                                 // Se encontrar a string "key="
        keyIndex += 4;                                      // Incrementa o índice para apontar para o início do valor do cookie
        int endIndex = cookies.indexOf(";", keyIndex);      // Procura pelo caractere ';' para delimitar o fim do valor do cookie
        cookieKey = cookies.substring(keyIndex, endIndex);  // Extrai o valor do cookie da string de cookies
      }
    }

    // Obtém o ID do usuário correspondente à chave do cookie (se houver)
    int idUser = getIdByCookieKey(cookieKey);
    /* Serial.print("idUser by cookie: ");
    Serial.println(idUser); */
    DataUser data = getDataUser(idUser);
    if (idUser != -1 && data.tipo != userInicial) {

      addLogAtividade("Download arquivo Datalogger", data.username, "Usuário realizou download do arquivo do Datalogger", data.tipo);
      request->send(SD, "/Data_logger_dB_CO.csv", String(), true);
    } else {
      request->redirect("/login.html");
    }
    pausarGravacao = false;
  });

  server.on("/configuracoes.html", HTTP_GET, [](AsyncWebServerRequest* request) {
    pausarGravacao = true;
    Serial.println("[PAGE] /configuracoes.html");
    String cookies = "";
    if (request->hasHeader("Cookie")) {
      AsyncWebHeader* h = request->getHeader("Cookie");
      cookies = h->value().c_str();
    }

    String cookieKey = getValorChaveFromCookie(cookies, "key");

    // Obtém o ID do usuário correspondente à chave do cookie (se houver)
    int idUser = getIdByCookieKey(cookieKey);
    /* Serial.print("idUser by cookie: ");
    Serial.println(idUser); */

    if (idUser != -1 && getDataUser(idUser).tipo == userCoordenador) {
      request->send(LittleFS, "/admin/configuracoes.html", String(), false, [cookies](const String& var) -> String {
        return processor(var, cookies);
      });
    } else {
      request->redirect("/login.html");
    }
    pausarGravacao = false;
  });

  server.on("/gerenciar-usuarios.html", HTTP_GET, [](AsyncWebServerRequest* request) {
    pausarGravacao = true;
    Serial.println("[PAGE] /gerenciar-usuarios.html");
    String cookies = "";
    if (request->hasHeader("Cookie")) {
      AsyncWebHeader* h = request->getHeader("Cookie");
      cookies = h->value().c_str();
    }

    String cookieKey = getValorChaveFromCookie(cookies, "key");

    // Obtém o ID do usuário correspondente à chave do cookie (se houver)
    int idUser = getIdByCookieKey(cookieKey);
    /* Serial.print("idUser by cookie: ");
    Serial.println(idUser); */

    if (idUser != -1 && getDataUser(idUser).tipo == userCoordenador) {
      request->send(LittleFS, "/admin/gerenciar-usuarios.html", String(), false, [cookies](const String& var) -> String {
        return processor(var, cookies);
      });
    } else {
      request->redirect("/login.html");
    }
    pausarGravacao = false;
  });

  server.on("/log-atividades.html", HTTP_GET, [](AsyncWebServerRequest* request) {
    pausarGravacao = true;
    Serial.println("[PAGE] /log-atividades.html");
    String cookies = "";
    if (request->hasHeader("Cookie")) {
      AsyncWebHeader* h = request->getHeader("Cookie");
      cookies = h->value().c_str();
    }

    String cookieKey = getValorChaveFromCookie(cookies, "key");

    // Obtém o ID do usuário correspondente à chave do cookie (se houver)
    int idUser = getIdByCookieKey(cookieKey);
    /* Serial.print("idUser by cookie: ");
    Serial.println(idUser); */

    if (idUser != -1 && getDataUser(idUser).tipo == userCoordenador) {
      request->send(LittleFS, "/admin/log-atividades.html", String(), false, [cookies](const String& var) -> String {
        return processor(var, cookies);
      });
    } else {
      request->redirect("/login.html");
    }
    pausarGravacao = false;

    pausarGravacao = false;
  });

  //API
  server.on("/login", HTTP_POST, [](AsyncWebServerRequest* request) {
    pausarGravacao = true;
    Serial.println("[API] /login");
    String cookieKey = "";
    if (request->hasHeader("Cookie")) {
      AsyncWebHeader* h = request->getHeader("Cookie");
      String cookies = h->value().c_str();
      int keyIndex = cookies.indexOf("key=");
      if (keyIndex != -1) {                                 // Se encontrar a string "key="
        keyIndex += 4;                                      // Incrementa o índice para apontar para o início do valor do cookie
        int endIndex = cookies.indexOf(";", keyIndex);      // Procura pelo caractere ';' para delimitar o fim do valor do cookie
        cookieKey = cookies.substring(keyIndex, endIndex);  // Extrai o valor do cookie da string de cookies
      }
    }

    // Obtém o ID do usuário correspondente à chave do cookie (se houver)
    int idUser = getIdByCookieKey(cookieKey);
    /* Serial.print("idUser by cookie: ");
    Serial.println(idUser); */
    if (idUser != -1) {  // Caso o usuário esteja autenticado
      Serial.println("JA_AUTENTICADO");
      request->send(403, "text/plain", "JA_AUTENTICADO");
    } else {
      if (request->hasParam("username", true) && request->hasParam("password", true)) {
        String username = request->getParam("username", true)->value().c_str();
        String password = request->getParam("password", true)->value().c_str();

        if (username.length() < 3 || username.length() > 12) {
          request->send(400, "text/plain", "USERNAME");
        } else if (password.length() < 6 || password.length() > 64) {
          request->send(400, "text/plain", "PASSWORD");
        } else {
          DataUser data = getDataUser(username, password);
          if (data.id != -1) {
            String cookie = geraCookie();
            if (guardarCookie(cookie, data.id)) {
              addLogAtividade("Login no sistema", data.username, "Usuário logou no sistema", data.tipo);
              // Adicionar o cookie na resposta
              String strKey = "key=";              // Adiciona o nome do cookie como 'key'
              strKey += cookie;                    // Adiciona o valor do cookie gerado
              strKey += ";Max-Age=300;HttpOnly;";  // Configura a duração máxima do cookie em 300 segundos (5 minutos), e define que ele só poderá ser acessado por HTTP (e não por Javascript)
              if (data.tipo == userInicial) {
                AsyncWebServerResponse* response = request->beginResponse(303, "text/plain", "USER_INICIAL");  // Cria uma resposta HTTP com código de status 200 (OK) e corpo "OK"
                response->addHeader("Set-Cookie", strKey);                                                     // Adiciona um cabeçalho "Set-Cookie" à resposta, contendo a string "strKey" configurada acima
                request->send(response);
              } else {
                AsyncWebServerResponse* response = request->beginResponse(200, "text/plain", "OK");  // Cria uma resposta HTTP com código de status 200 (OK) e corpo "OK"
                response->addHeader("Set-Cookie", strKey);                                           // Adiciona um cabeçalho "Set-Cookie" à resposta, contendo a string "strKey" configurada acima
                request->send(response);
              }


            } else {
              request->send(507, "text/plain", "MUITAS_SESSOES");  // mais de 40 sessões em menos de 5 minutos
            }


          } else {
            addLogAtividade("Tentativa de login", "-", "Alguém tentou realizar login no sistema com os dados: USER [" + username + "] e SENHA [" + password + "]", -1);
            request->send(401, "text/plain", "NAO_AUTORIZADO");
          }
        }

      } else {
        /* Serial.print("Resultado: ");
        Serial.println("Erro de parametros"); */
        request->send(400, "text/plain", "REQUEST_INVALIDA");
      }
    }
    pausarGravacao = false;
  });

  server.on("/logout", HTTP_GET, [](AsyncWebServerRequest* request) {
    pausarGravacao = true;
    String cookieKey = "";
    if (request->hasHeader("Cookie")) {
      AsyncWebHeader* h = request->getHeader("Cookie");
      String cookies = h->value().c_str();
      int keyIndex = cookies.indexOf("key=");
      if (keyIndex != -1) {                                 // Se encontrar a string "key="
        keyIndex += 4;                                      // Incrementa o índice para apontar para o início do valor do cookie
        int endIndex = cookies.indexOf(";", keyIndex);      // Procura pelo caractere ';' para delimitar o fim do valor do cookie
        cookieKey = cookies.substring(keyIndex, endIndex);  // Extrai o valor do cookie da string de cookies
      }
    }

    // Obtém o ID do usuário correspondente à chave do cookie (se houver)
    int idUser = getIdByCookieKey(cookieKey);
    /* Serial.print("idUser by cookie: ");
    Serial.println(idUser); */
    if (idUser != -1) {
      DataUser data = getDataUser(idUser);
      addLogAtividade("Logout no sistema", data.username, "Usuário fez logout do sistema", data.tipo);
    }
    fazerLogout(cookieKey);
    request->send(200, "text/plain", "OK");
    pausarGravacao = false;
  });

  server.on("/meu-perfil", HTTP_POST, [](AsyncWebServerRequest* request) {
    pausarGravacao = true;
    Serial.println("[API] /meu-perfil");
    String cookieKey = "";
    if (request->hasHeader("Cookie")) {
      AsyncWebHeader* h = request->getHeader("Cookie");
      String cookies = h->value().c_str();
      int keyIndex = cookies.indexOf("key=");
      if (keyIndex != -1) {                                 // Se encontrar a string "key="
        keyIndex += 4;                                      // Incrementa o índice para apontar para o início do valor do cookie
        int endIndex = cookies.indexOf(";", keyIndex);      // Procura pelo caractere ';' para delimitar o fim do valor do cookie
        cookieKey = cookies.substring(keyIndex, endIndex);  // Extrai o valor do cookie da string de cookies
      }
    }

    // Obtém o ID do usuário correspondente à chave do cookie (se houver)
    int idUser = getIdByCookieKey(cookieKey);
    /* Serial.print("idUser by cookie: ");
    Serial.println(idUser); */
    if (idUser != -1) {  // Caso o usuário esteja autenticado
      DataUser dataUser = getDataUser(idUser);
      bool ehUsuarioInicial = dataUser.tipo == userInicial ? true : false;
      String usernameAtual = dataUser.username;

      if (request->hasParam("username", true) && request->hasParam("telephone", true) && request->hasParam("name", true)) {

        String username = request->getParam("username", true)->value().c_str();
        String telephone = request->getParam("telephone", true)->value().c_str();
        String nome = request->getParam("name", true)->value().c_str();

        if (username.length() < 3 || username.length() > 12) {
          request->send(400, "text/plain", "USERNAME");
        } else if (usernameExiste(username, usernameAtual)) {
          request->send(400, "text/plain", "USERNAME_JA_EXISTE");
        } else if (telephone.length() < 7 || telephone.length() > 25) {
          request->send(400, "text/plain", "TELEPHONE");
        } else if (nome.length() < 3 || nome.length() > 60) {
          request->send(400, "text/plain", "NOME");
        } else {
          if (request->hasParam("actual-password", true) && request->hasParam("password", true)) {

            String actualPassword = request->getParam("actual-password", true)->value().c_str();
            String newPassword = request->getParam("password", true)->value().c_str();

            if (actualPassword.length() < 6 || actualPassword.length() > 64) {
              request->send(400, "text/plain", "ACTUAL_PASSWORD");
            } else if (newPassword.length() < 6 || newPassword.length() > 64) {
              request->send(400, "text/plain", "PASSWORD");
            } else if (actualPassword == newPassword) {
              request->send(400, "text/plain", "SENHAS_IDENTICAS");
            } else {
              // salvar aqui todos MAIS senha

              Serial.print("senhaValida: ");
              bool senhaValida = getDataUser(usernameAtual, actualPassword).id != -1;
              Serial.println(senhaValida);

              if (senhaValida) {
                int tipo;
                if (ehUsuarioInicial) {
                  tipo = userCoordenador;
                } else {
                  tipo = -1;
                }

                if (rtcPerdeuAHora) {
                  request->send(400, "text/plain", "ALTERE_HORARIO_ANTES");
                } else {
                  DateTime now = myRTC.now();
                  String strDateTime = formataParaDoisDigitos(now.day());
                  strDateTime += "/";
                  strDateTime += formataParaDoisDigitos(now.month());
                  strDateTime += "/";
                  strDateTime += String(now.year());

                  if (!ehUsuarioInicial) {
                    strDateTime = "";
                  }

                  String strTipo = "";
                  if (tipo == userInicial) {
                    strTipo = "Inicial";
                  } else if (tipo == userCoordenador) {
                    strTipo = "Coordenador";
                  } else if (tipo == userComum) {
                    strTipo = "Comum";
                  } else {
                    strTipo = "-";
                  }

                  if (strTipo == "-") {
                    addLogAtividade("Usuário modificou seus dados", usernameAtual, "Usuário alterou seus dados: NOVO USERNAME [" + username + "]", dataUser.tipo);
                  } else {
                    addLogAtividade("Usuário modificou seus dados", usernameAtual, "Usuário alterou seus dados: NOVO USERNAME [" + username + "], NOVO TIPO [" + strTipo + "]", dataUser.tipo);
                  }

                  alterarDadosUserById(idUser, username, nome, telephone, newPassword, tipo, strDateTime);
                  request->send(200, "text/plain", "OK");
                }

                //request->send(200, "text/plain", "OK");
              } else {
                fazerLogout(cookieKey);
                request->send(401, "text/plain", "NAO_AUTORIZADO_SENHA");
              }
            }

          } else if (ehUsuarioInicial) {
            request->send(400, "text/plain", "OBRIGATORIO_MUDAR_SENHA");
          } else if (!request->hasParam("actual-password", true) && !request->hasParam("password", true)) {
            // salvar aqui todos MENOS senha
            request->send(200, "text/plain", "OK");
            addLogAtividade("Usuário modificou seus dados", usernameAtual, "Usuário alterou seus dados: NOVO USERNAME [" + username + "]", dataUser.tipo);
            alterarDadosUserById(idUser, username, nome, telephone, "", -1, "");
          } else {
            request->send(400, "text/plain", "REQUEST_INVALIDA");
          }
        }

      } else {
        request->send(400, "text/plain", "REQUEST_INVALIDA");
      }

    } else {
      request->send(401, "text/plain", "NAO_AUTORIZADO");
    }
    pausarGravacao = false;
  });

  server.on("/get-time", HTTP_GET, [](AsyncWebServerRequest* request) {
    pausarGravacao = true;
    String cookieKey = "";
    if (request->hasHeader("Cookie")) {
      AsyncWebHeader* h = request->getHeader("Cookie");
      String cookies = h->value().c_str();
      int keyIndex = cookies.indexOf("key=");
      if (keyIndex != -1) {                                 // Se encontrar a string "key="
        keyIndex += 4;                                      // Incrementa o índice para apontar para o início do valor do cookie
        int endIndex = cookies.indexOf(";", keyIndex);      // Procura pelo caractere ';' para delimitar o fim do valor do cookie
        cookieKey = cookies.substring(keyIndex, endIndex);  // Extrai o valor do cookie da string de cookies
      }
    }

    // Obtém o ID do usuário correspondente à chave do cookie (se houver)
    int idUser = getIdByCookieKey(cookieKey);

    if (idUser != -1) {
      if (rtcPerdeuAHora) {
        request->send(400, "text/plain", "ALTERE_HORARIO_ANTES");
      } else {

        String tempo = "";
        DateTime time = myRTC.now();
        tempo += formataParaDoisDigitos(time.day());
        tempo += "/";
        tempo += formataParaDoisDigitos(time.month());
        tempo += "/";
        tempo += time.year();
        tempo += " ";
        tempo += formataParaDoisDigitos(time.hour());
        tempo += ":";
        tempo += formataParaDoisDigitos(time.minute());
        tempo += ":";
        tempo += formataParaDoisDigitos(time.second());
        request->send(200, "text/plain", tempo);
      }

    } else {
      request->send(401, "text/plain", "NAO_AUTORIZADO");
    }
    pausarGravacao = false;
  });

  server.on("/set-time", HTTP_POST, [](AsyncWebServerRequest* request) {
    pausarGravacao = true;
    Serial.println("[API] /set-time");
    String cookieKey = "";
    if (request->hasHeader("Cookie")) {
      AsyncWebHeader* h = request->getHeader("Cookie");
      String cookies = h->value().c_str();
      int keyIndex = cookies.indexOf("key=");
      if (keyIndex != -1) {                                 // Se encontrar a string "key="
        keyIndex += 4;                                      // Incrementa o índice para apontar para o início do valor do cookie
        int endIndex = cookies.indexOf(";", keyIndex);      // Procura pelo caractere ';' para delimitar o fim do valor do cookie
        cookieKey = cookies.substring(keyIndex, endIndex);  // Extrai o valor do cookie da string de cookies
      }
    }

    // Obtém o ID do usuário correspondente à chave do cookie (se houver)
    int idUser = getIdByCookieKey(cookieKey);
    /* Serial.print("idUser by cookie: ");
    Serial.println(idUser); */
    DataUser dataUser = getDataUser(idUser);

    if (idUser != -1 && dataUser.tipo == userCoordenador) {  // Caso o usuário esteja autenticado
      if (request->hasParam("hora", true) && request->hasParam("data", true)) {
        String horario = request->getParam("hora", true)->value().c_str();
        String data = request->getParam("data", true)->value().c_str();

        int indiceInicio, indiceFinal;
        indiceInicio = 0;
        indiceFinal = horario.indexOf(":");
        String hora = horario.substring(indiceInicio, indiceFinal);

        indiceInicio = indiceFinal + 1;
        String minuto = horario.substring(indiceInicio);


        indiceInicio = 0;
        indiceFinal = data.indexOf("-");
        String ano = data.substring(indiceInicio, indiceFinal);

        indiceInicio = indiceFinal + 1;
        indiceFinal = data.indexOf("-", indiceInicio);
        String mes = data.substring(indiceInicio, indiceFinal);

        indiceInicio = indiceFinal + 1;
        String dia = data.substring(indiceInicio);


        if (hora.length() == 0 || minuto.length() == 0 || (hora.toInt() == 0 && hora != "00") || (minuto.toInt() == 0 && minuto != "00") || hora.toInt() < 0 || hora.toInt() > 23 || minuto.toInt() < 0 || minuto.toInt() > 59) {
          request->send(400, "text/plain", "HORA");
        } else if (ano.toInt() < 2023 || mes.toInt() < 1 || dia.toInt() < 1 || ano.toInt() > 2099 || mes.toInt() > 12 || dia.toInt() > 31) {
          request->send(400, "text/plain", "DATA");
        } else {

          /* Serial.print("hora: ");
          Serial.println(hora);
          Serial.print("minuto: ");
          Serial.println(minuto);

          Serial.print("ano: ");
          Serial.println(ano);
          Serial.print("mes: ");
          Serial.println(mes);
          Serial.print("dia: ");
          Serial.println(dia); */


          addLogAtividade("Usuário modificou configurações", dataUser.username, "Usuário alterou configurações de tempo para os dados: HORARIO [" + horario + "] e DATA [" + data + "]", dataUser.tipo);
          rtcPerdeuAHora = false;
          myRTC.adjust(DateTime(ano.toInt(), mes.toInt(), dia.toInt(), hora.toInt(), minuto.toInt(), 0));

          request->send(200, "text/plain", "OK");
        }

      } else {
        request->send(400, "text/plain", "REQUEST_INVALIDA");
      }
    } else {
      request->send(401, "text/plain", "NAO_AUTORIZADO");
    }
    pausarGravacao = false;
  });

  server.on("/set-data-wifi", HTTP_POST, [](AsyncWebServerRequest* request) {
    pausarGravacao = true;
    Serial.println("[API] /set-data-wifi");
    String cookieKey = "";
    if (request->hasHeader("Cookie")) {
      AsyncWebHeader* h = request->getHeader("Cookie");
      String cookies = h->value().c_str();
      int keyIndex = cookies.indexOf("key=");
      if (keyIndex != -1) {                                 // Se encontrar a string "key="
        keyIndex += 4;                                      // Incrementa o índice para apontar para o início do valor do cookie
        int endIndex = cookies.indexOf(";", keyIndex);      // Procura pelo caractere ';' para delimitar o fim do valor do cookie
        cookieKey = cookies.substring(keyIndex, endIndex);  // Extrai o valor do cookie da string de cookies
      }
    }

    // Obtém o ID do usuário correspondente à chave do cookie (se houver)
    int idUser = getIdByCookieKey(cookieKey);
    /* Serial.print("idUser by cookie: ");
    Serial.println(idUser); */
    DataUser data = getDataUser(idUser);
    if (idUser != -1 && data.tipo == userCoordenador) {  // Caso o usuário esteja autenticado
      if (request->hasParam("pre-ssid", true) && request->hasParam("placa-ssid", true) && request->hasParam("senha-wifi", true)) {
        String prefixoSsid = request->getParam("pre-ssid", true)->value().c_str();
        String placaSsid = request->getParam("placa-ssid", true)->value().c_str();
        String senhaWifi = request->getParam("senha-wifi", true)->value().c_str();


        if (prefixoSsid.length() < 4 || prefixoSsid.length() > 22) {
          request->send(400, "text/plain", "PRE_SSID");
        } else if (placaSsid.length() < 4 || placaSsid.length() > 10) {
          request->send(400, "text/plain", "PLACA_CARRO");
        } else if ((senhaWifi.length() < 6 && senhaWifi.length() != 0) || senhaWifi.length() > 64) {
          request->send(400, "text/plain", "SENHA");
        } else {

          /* Serial.print("prefixoSsid: ");
          Serial.println(prefixoSsid);
          Serial.print("placaSsid: ");
          Serial.println(placaSsid);
          Serial.print("senhaWifi: ");
          Serial.println(senhaWifi); */

          addLogAtividade("Usuário modificou configurações", data.username, "Usuário alterou configurações de wifi para os dados: PREFIXO SSID [" + prefixoSsid + "], PLACA CARRO SSID [" + placaSsid + "] e SENHA [" + senhaWifi + "]", data.tipo);

          setPrefixoSsid(prefixoSsid);
          setPlacaSsid(placaSsid);
          setSsidWifi(senhaWifi);

          request->send(200, "text/plain", "OK");
          espProgramadoReiniciar = true;
        }

      } else {
        request->send(400, "text/plain", "REQUEST_INVALIDA");
      }
    } else {
      request->send(401, "text/plain", "NAO_AUTORIZADO");
    }
    pausarGravacao = false;
  });

  server.on("/get-dados-sensores", HTTP_GET, [](AsyncWebServerRequest* request) {
    pausarGravacao = true;
    Serial.println("[API] /get-dados-sensores");
    String cookieKey = "";
    if (request->hasHeader("Cookie")) {
      AsyncWebHeader* h = request->getHeader("Cookie");
      String cookies = h->value().c_str();
      int keyIndex = cookies.indexOf("key=");
      if (keyIndex != -1) {                                 // Se encontrar a string "key="
        keyIndex += 4;                                      // Incrementa o índice para apontar para o início do valor do cookie
        int endIndex = cookies.indexOf(";", keyIndex);      // Procura pelo caractere ';' para delimitar o fim do valor do cookie
        cookieKey = cookies.substring(keyIndex, endIndex);  // Extrai o valor do cookie da string de cookies
      }
    }

    // Obtém o ID do usuário correspondente à chave do cookie (se houver)
    int idUser = getIdByCookieKey(cookieKey);
    /* Serial.print("idUser by cookie: ");
    Serial.println(idUser); */
    if (idUser != -1) {  // Caso o usuário esteja autenticado

      String json = "{";
      json += "\"DB\":" + valor_db + ",";
      json += "\"CO\":" + valor_co + ",";
      json += "\"C3H8O3\":" + valor_c3 + ",";
      json += "\"SD\":" + String(SD_present == true ? "1" : "0");

      if (SD_present && SD.usedBytes() != 0) {
        uint64_t cardSize = SD.totalBytes() / 1024;  // Em Kilobytes (KB)
        json += ",";
        json += "\"CAPACIDADE_SD\":" + String(cardSize) + ",";  // Em Kb
        json += "\"OCUPADO_SD\":" + String(SD.usedBytes() / 1024) + ",";
        json += "\"LIVRE_SD\":" + String((SD.totalBytes() / 1024) - (SD.usedBytes() / 1024));
      }
      json += "}";

      request->send(200, "application/json", json);
    } else {
      request->send(401, "text/plain", "NAO_AUTORIZADO");
    }
    pausarGravacao = false;
  });

  server.on("/get-data-users", HTTP_GET, [](AsyncWebServerRequest* request) {
    pausarGravacao = true;
    Serial.println("[API] /get-data-users");
    String cookies = "";
    if (request->hasHeader("Cookie")) {
      AsyncWebHeader* h = request->getHeader("Cookie");
      cookies = h->value().c_str();
    }

    String cookieKey = getValorChaveFromCookie(cookies, "key");

    // Obtém o ID do usuário correspondente à chave do cookie (se houver)
    int idUser = getIdByCookieKey(cookieKey);
    /* Serial.print("idUser by cookie: ");
    Serial.println(idUser); */
    DataUser data = getDataUser(idUser);

    if (idUser != -1 && data.tipo == userCoordenador) {  // Caso o usuário esteja autenticado

      if (!request->hasParam("origin")) {
        addLogAtividade("Download arquivo Backup Usuários", data.username, "Usuário realizou download do arquivo de backup de dados dos usuários", data.tipo);
      }
      String csv = getDataUsers();

      request->send(200, "text/csv", csv);

    } else {
      request->send(401, "text/plain", "NAO_AUTORIZADO");
    }
    pausarGravacao = false;
  });

  server.on("/add-user", HTTP_POST, [](AsyncWebServerRequest* request) {
    pausarGravacao = true;
    Serial.println("[API] /add-user");
    String cookies = "";
    if (request->hasHeader("Cookie")) {
      AsyncWebHeader* h = request->getHeader("Cookie");
      cookies = h->value().c_str();
    }

    String cookieKey = getValorChaveFromCookie(cookies, "key");

    // Obtém o ID do usuário correspondente à chave do cookie (se houver)
    int idUser = getIdByCookieKey(cookieKey);
    /* Serial.print("idUser by cookie: ");
    Serial.println(idUser); */
    DataUser data = getDataUser(idUser);

    if (idUser != -1 && data.tipo == userCoordenador) {  // Caso o usuário esteja autenticado

      if (request->hasParam("name", true) && request->hasParam("username", true) && request->hasParam("telephone", true) && request->hasParam("password", true)) {
        String name = request->getParam("name", true)->value().c_str();
        String username = request->getParam("username", true)->value().c_str();
        String telephone = request->getParam("telephone", true)->value().c_str();
        String password = request->getParam("password", true)->value().c_str();
        String usernameAtual = getDataUser(idUser).username;


        if (name.length() < 3 || name.length() > 60) {
          request->send(400, "text/plain", "NOME");
        } else if (username.length() < 3 || username.length() > 12) {
          request->send(400, "text/plain", "USERNAME");
        } else if (usernameExiste(username, usernameAtual)) {
          request->send(400, "text/plain", "USERNAME_JA_EXISTE");
        } else if (password.length() < 6 || password.length() > 64) {
          request->send(400, "text/plain", "PASSWORD");
        } else if (telephone.length() < 7 || telephone.length() > 25) {
          request->send(400, "text/plain", "TELEPHONE");
        } else {

          DateTime now = myRTC.now();
          String dataInscricao = formataParaDoisDigitos(now.day());
          dataInscricao += "/";
          dataInscricao += formataParaDoisDigitos(now.month());
          dataInscricao += "/";
          dataInscricao += String(now.year());

          addLogAtividade("Usuário adicionou um novo usuário", data.username, "Usuário adicionou um novo usuário, de username: @" + username, data.tipo);

          adicionarUsuario(username, name, telephone, password, userComum, dataInscricao);

          String csv = getDataUsers();

          request->send(200, "text/csv", csv);
        }

      } else {
        request->send(400, "text/plain", "REQUEST_INVALIDA");
      }
    } else {
      request->send(401, "text/plain", "NAO_AUTORIZADO");
    }
    pausarGravacao = false;
  });

  server.on("/edit-user", HTTP_POST, [](AsyncWebServerRequest* request) {
    pausarGravacao = true;
    Serial.println("[API] /edit-user");
    String cookies = "";
    if (request->hasHeader("Cookie")) {
      AsyncWebHeader* h = request->getHeader("Cookie");
      cookies = h->value().c_str();
    }

    String cookieKey = getValorChaveFromCookie(cookies, "key");

    // Obtém o ID do usuário correspondente à chave do cookie (se houver)
    int idUser = getIdByCookieKey(cookieKey);
    /* Serial.print("idUser by cookie: ");
    Serial.println(idUser); */

    DataUser data = getDataUser(idUser);

    if (idUser != -1 && data.tipo == userCoordenador) {  // Caso o usuário esteja autenticado

      if (request->hasParam("name", true) && request->hasParam("username", true) && request->hasParam("telephone", true) && request->hasParam("password", true)) {
        String id = request->getParam("id", true)->value().c_str();
        String name = request->getParam("name", true)->value().c_str();
        String username = request->getParam("username", true)->value().c_str();
        String telephone = request->getParam("telephone", true)->value().c_str();
        String password = request->getParam("password", true)->value().c_str();
        String usernameAEditar = request->getParam("usernameAEditar", true)->value().c_str();


        if (name.length() < 3 || name.length() > 60) {
          request->send(400, "text/plain", "NOME");
        } else if (username.length() < 3 || username.length() > 12) {
          request->send(400, "text/plain", "USERNAME");
        } else if (usernameExiste(username, usernameAEditar)) {
          request->send(400, "text/plain", "USERNAME_JA_EXISTE");
        } else if (password.length() < 6 || password.length() > 64) {
          request->send(400, "text/plain", "PASSWORD");
        } else if (telephone.length() < 7 || telephone.length() > 25) {
          request->send(400, "text/plain", "TELEPHONE");
        } else if (id.toInt() == 0 && id != "0") {
          request->send(400, "text/plain", "ID");
        } else {
          addLogAtividade("Usuário editou dados de usuário", data.username, "Usuário editou os dados do usuário: @" + username, data.tipo);

          alterarDadosUserById(id.toInt(), username, name, telephone, password, -1, "");

          String csv = getDataUsers();

          request->send(200, "text/csv", csv);
        }

      } else {
        request->send(400, "text/plain", "REQUEST_INVALIDA");
      }
    } else {
      request->send(401, "text/plain", "NAO_AUTORIZADO");
    }
    pausarGravacao = false;
  });

  server.on("/excluir-user", HTTP_POST, [](AsyncWebServerRequest* request) {
    pausarGravacao = true;
    Serial.println("[API] /excluir-user");
    String cookies = "";
    if (request->hasHeader("Cookie")) {
      AsyncWebHeader* h = request->getHeader("Cookie");
      cookies = h->value().c_str();
    }

    String cookieKey = getValorChaveFromCookie(cookies, "key");

    // Obtém o ID do usuário correspondente à chave do cookie (se houver)
    int idUser = getIdByCookieKey(cookieKey);
    /* Serial.print("idUser by cookie: ");
    Serial.println(idUser); */
    DataUser data = getDataUser(idUser);
    if (idUser != -1 && data.tipo == userCoordenador) {  // Caso o usuário esteja autenticado

      if (request->hasParam("id", true)) {
        String id = request->getParam("id", true)->value().c_str();

        if (id.toInt() == 0 && id != "0") {
          request->send(400, "text/plain", "ID");
        } else {
          addLogAtividade("Usuário excluiu um usuário", data.username, "Usuário excluiu o usuário de username: @" + getDataUser(id.toInt()).username, data.tipo);
          excluirUserById(id.toInt());

          String csv = getDataUsers();

          request->send(200, "text/csv", csv);
        }

      } else {
        request->send(400, "text/plain", "REQUEST_INVALIDA");
      }
    } else {
      request->send(401, "text/plain", "NAO_AUTORIZADO");
    }
    pausarGravacao = false;
  });

  server.on("/excluir-users", HTTP_POST, [](AsyncWebServerRequest* request) {
    pausarGravacao = true;
    Serial.println("[API] /excluir-users");
    String cookies = "";
    if (request->hasHeader("Cookie")) {
      AsyncWebHeader* h = request->getHeader("Cookie");
      cookies = h->value().c_str();
    }

    String cookieKey = getValorChaveFromCookie(cookies, "key");

    // Obtém o ID do usuário correspondente à chave do cookie (se houver)
    int idUser = getIdByCookieKey(cookieKey);
    /* Serial.print("idUser by cookie: ");
    Serial.println(idUser); */
    DataUser data = getDataUser(idUser);

    if (idUser != -1 && data.tipo == userCoordenador) {  // Caso o usuário esteja autenticado

      if (request->hasParam("confirmacao", true)) {
        String confirmacao = request->getParam("confirmacao", true)->value().c_str();

        if (confirmacao != "quero excluir todos") {
          request->send(400, "text/plain", "CONFIRMACAO");
        } else {

          addLogAtividade("Usuário excluiu todos outros usuários", data.username, "Usuário excluiu todos os outros usuários.", data.tipo);
          excluirTodosUsers();

          String csv = getDataUsers();

          request->send(200, "text/csv", csv);
        }

      } else {
        request->send(400, "text/plain", "REQUEST_INVALIDA");
      }
    } else {
      request->send(401, "text/plain", "NAO_AUTORIZADO");
    }
    pausarGravacao = false;
  });

  server.on("/get-logs", HTTP_GET, [](AsyncWebServerRequest* request) {
    pausarGravacao = true;
    Serial.println("[API] /get-logs");
    String cookies = "";
    if (request->hasHeader("Cookie")) {
      AsyncWebHeader* h = request->getHeader("Cookie");
      cookies = h->value().c_str();
    }

    String cookieKey = getValorChaveFromCookie(cookies, "key");

    // Obtém o ID do usuário correspondente à chave do cookie (se houver)
    int idUser = getIdByCookieKey(cookieKey);
    /* Serial.print("idUser by cookie: ");
    Serial.println(idUser); */
    DataUser data = getDataUser(idUser);
    if (idUser != -1 && data.tipo == userCoordenador) {  // Caso o usuário esteja autenticado


      if (!request->hasParam("origin")) {
        addLogAtividade("Download arquivo Logs", data.username, "Usuário realizou download do arquivo de logs de segurança", data.tipo);
      }

      String csv = getLogAtividade();

      request->send(200, "text/csv", csv);

    } else {
      request->send(401, "text/plain", "NAO_AUTORIZADO");
    }
    pausarGravacao = false;
  });

  server.on("/excluir-logs", HTTP_POST, [](AsyncWebServerRequest* request) {
    pausarGravacao = true;
    Serial.println("[API] /excluir-logs");
    String cookies = "";
    if (request->hasHeader("Cookie")) {
      AsyncWebHeader* h = request->getHeader("Cookie");
      cookies = h->value().c_str();
    }

    String cookieKey = getValorChaveFromCookie(cookies, "key");

    // Obtém o ID do usuário correspondente à chave do cookie (se houver)
    int idUser = getIdByCookieKey(cookieKey);
    /* Serial.print("idUser by cookie: ");
    Serial.println(idUser); */
    DataUser data = getDataUser(idUser);

    if (idUser != -1 && data.tipo == userCoordenador) {  // Caso o usuário esteja autenticado

      if (request->hasParam("confirmacao", true)) {
        String confirmacao = request->getParam("confirmacao", true)->value().c_str();

        if (confirmacao != "quero excluir todos") {
          request->send(400, "text/plain", "CONFIRMACAO");
        } else {

          excluirTodosLogs();

          addLogAtividade("Usuário excluiu todos logs", data.username, "Usuário excluiu todos os dados de log de atividade do sistema", data.tipo);

          String csv = getLogAtividade();

          request->send(200, "text/csv", csv);
        }

      } else {
        request->send(400, "text/plain", "REQUEST_INVALIDA");
      }
    } else {
      request->send(401, "text/plain", "NAO_AUTORIZADO");
    }
    pausarGravacao = false;
  });

  server.onNotFound([](AsyncWebServerRequest* request) {
    pausarGravacao = true;
    Serial.println("[PAGE] /404.html");
    String cookies = "";
    if (request->hasHeader("Cookie")) {
      AsyncWebHeader* h = request->getHeader("Cookie");
      cookies = h->value().c_str();
    }

    String cookieKey = getValorChaveFromCookie(cookies, "key");
    request->send(LittleFS, "/404.html", String(), false, [cookies](const String& var) -> String {
      return processor(var, cookies);
    });
    pausarGravacao = false;
  });


  server.begin();
  Serial.println("HTTP server started");
  MDNS.addService("http", "tcp", 80);

  mpu_on();
  //~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
  if (!SD.begin(SD_CS_pin)) {
    Serial.println(F("Erro no cartao de memoria"));
    SD_present = false;

  } else {
    Serial.println(F("Cartão de memoria inicializado com sucesso..."));
    SD_present = true;
    readFile(SD, "/Data_logger_dB_CO.csv");
  }

  //~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~/
  rf_off();
  Serial.print("wifi off");
  calibrate();
}



void loop(void) {
  if (espProgramadoReiniciar) {
    ESP.restart();
  }
  ArduinoOTA.handle();

  if (pausarGravacao == false) {
    sensoR();
    configureStar();
    parado();
  }
  delay(1);
}

////VOID GERAL////
void tempo_dB_CO()  ////////////////////////// data e hora
{
  DateTime now = myRTC.now();
  ano = now.year(), DEC;
  mes = now.month(), DEC;
  dia = now.day(), DEC;
  hora = now.hour(), DEC;
  minuto = now.minute(), DEC;
  segundo = now.second(), DEC;
  DATA = formataParaDoisDigitos(dia) + "/ " + formataParaDoisDigitos(mes) + "/ " + (String)ano;
  HORA = formataParaDoisDigitos(hora) + ":" + formataParaDoisDigitos(minuto) + ":" + formataParaDoisDigitos(segundo);
  Serial.print(DATA + " ");
  Serial.print(HORA + " ");
}
//~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
void CO()  ////////////////////////// leitura sensor CO
{
  readPpm();
  valor_co = (String)valorCO;
  Serial.print("CO: ");
  Serial.print(valor_co + " ");
}

//~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

void C3()  ////////////////////////// leitura sensor CO
{
  readPpmc3();
  valor_c3 = (String)valorc3;
  Serial.print("C3: ");
  Serial.println(valor_c3 + " ");
}

//~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~


///~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
void dB() {
  unsigned long startMillis = millis();  // Start of sample window
  float peakToPeak = 0;                  // peak-to-peak level
  unsigned int signalMax = 0;            //minimum value
  unsigned int signalMin = 4095;         //maximum value

  // collect data for 50 mS
  while (millis() - startMillis < sampleWindow) {
    sample = analogRead(dBPin);  //get reading from microphone
    if (sample < 4095)           // toss out spurious readings
    {
      if (sample > signalMax) {
        signalMax = sample;  // save just the max levels
      } else if (sample < signalMin) {
        signalMin = sample;  // save just the min levels
      }
    }
  }

  peakToPeak = signalMax - signalMin;                          // max - min = peak-peak amplitude
  float db23 = mapfloat(peakToPeak, 50.0, 500.0, 49.5, 90.0);  //calibrate for deciBels
  valor_db = (String)db23;
  Serial.print("DB: ");
  Serial.print(valor_db + " ");
}

//~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
void writeFile(fs::FS& fs, String path, String message) {
  Serial.print("Writing file: ");
  Serial.println(path);
  File file_db_co = fs.open(path, FILE_WRITE);
  if (!file_db_co) {
    Serial.println("Failed to open file for writing");
    return;
  }
  if (file_db_co.println(message)) {
    Serial.println("File written");
  } else {
    Serial.println("Write failed");
  }
  file_db_co.close();
}
//~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
void grava_dados_db_co() {
  tempo_dB_CO();
  dB();
  CO();
  C3();
  dados = (DATA + "," + HORA + "," + (String)valor_db + "," + valor_co + "," + valor_c3 + "\n");
}

//~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
void readFile(fs::FS& fs, String path) {

  File file_db_co = fs.open(path);
  if (!file_db_co) {
    writeFile(SD, "/Data_logger_dB_CO.csv", " DATA, HORA, DECIBEL, M.CARBONO, GLICEROL ");
  }
  file_db_co.close();
}

void appendFile(fs::FS& fs, String path, String message) {


  File file_db_co = fs.open(path, FILE_APPEND);
  if (!file_db_co) {
    SD_present = false;
    Serial.println("[ERRO] o sd card não está presente. Ao reconecta-lo, favor reiniciar o Datalogger.");
  } else {
    SD_present = true;
  }

  if (file_db_co.print(message)) {
    Serial.println("Gravado SDCard");
  } else {
    Serial.println("Falha ao gravar SdCard");
  }
  file_db_co.close();
}
//~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
void rf_on() {

  bool bye = WiFi.setSleep(false);
  WiFi.mode(WIFI_AP);
  delay(30);
  WiFi.softAP(ssid.c_str(), senhaWifi.c_str());  // add Wi-Fi networks you want to connect to, it connects strongest to weakest
  Serial.println("Connected to WiFi");
}
//~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
void rf_off() {
  bool bye = WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
  bye = WiFi.setSleep(true);  //recebe beacons apenas
  delay(30);
}
//~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
void mpu_on() {
  Serial.println("Teste Acelerometro");
  if (!mpu.begin()) {
    Serial.println("Falha ao comunicar");
    //while (1) {
    //  delay(10);
    // }
  }
  Serial.println("Acelerometro ok");
  mpu.setHighPassFilter(MPU6050_HIGHPASS_0_63_HZ);
  mpu.setMotionDetectionThreshold(1);
  mpu.setMotionDetectionDuration(20);
  mpu.setInterruptPinLatch(true);  // Keep it latched.  Will turn off when reinitialized.
  mpu.setInterruptPinPolarity(true);
  mpu.setMotionInterrupt(true);
  delay(100);
}

void configureStar() {
  if (digitalRead(readseet) == LOW && !wifi_on_off) {
    tempoInicioPressionamento = millis();
    rf_on();
    Serial.println("wifi on");
    Serial.println("Pronto para aceitar conexões BLE!");
    wifi_on_off = true;
  }

  if (wifi_on_off && millis() - tempoInicioPressionamento >= 1860000) {
    //rf_off();
    Serial.println("wifi off");
    wifi_on_off = false;
  }
}


void parado() {
  if (m3 == 1) {
    if (mpu.getMotionInterruptStatus()) {
      m2 = 1;
    } else {
      m2 = 0;
    }
    delay(2000);
    if (m2 == 0) {

      if (!carroParado) {
        tempoInicioParado = millis();
        carroParado = true;

      } else {
        if (millis() - tempoInicioParado >= TEMPO_MINIMO && m2 == 0) {

          Serial.println("carro pararado a 30min");

        } else {
          grava_dados_db_co();
          appendFile(SD, "/Data_logger_dB_CO.csv", dados);
        }
      }
    } else if (m2 == 1) {
      Serial.println("carro andando");
      grava_dados_db_co();
      appendFile(SD, "/Data_logger_dB_CO.csv", dados);
      carroParado = false;
    }
  }
}

void readPpm() {
  readRs();
  valorCO = _COEF_A0 * pow(valorRs / R0, _COEF_A1);
}

void readRs() {
  readRsRL();
  valorRs = _LOAD_RES * voltage;
}

void readRsRL() {
  int voltage1 = analogRead(COpin);
  float voltage2 = (float)voltage1 * (v_in / 4095.0);
  voltage = (v_in - voltage2) / voltage2;
}
//////////////////////////////////////////////////
void readPpmc3() {
  readRsc3();
  valorc3 = _COEF_A0c3 * pow(valorRsc3 / R0c3, _COEF_A1c3);
}

void readRsc3() {
  readRsRLc3();
  valorRsc3 = _LOAD_RESc3 * voltagec3;
}

void readRsRLc3() {
  int voltage1c3 = analogRead(C3Pin);
  float voltage2c3 = (float)voltage1c3 * (v_inc3 / 4095.0);
  voltagec3 = (v_inc3 - voltage2c3) / voltage2c3;
}

void calibrate() {
  readRs();
  for (int i = 0; i <= CALIBRATION_SECONDS; i++) {
    delay(1000);
    R0 = valorRs / _CALIBRATION_CONSTANT;
    R0c3 = valorRs / _CALIBRATION_CONSTANT;
    Serial.print(".");
  }
  Serial.print(R0);
  Serial.println(" Calibrado");
}
void sensoR() {
  tempo_dB_CO();
  dB();
  CO();
  C3();
}

void configurarAssetsWebServer() {
  server.on("/assets/bootstrap/css/bootstrap.min.css", HTTP_GET, [](AsyncWebServerRequest* request) {
    request->send(LittleFS, "/assets/bootstrap/css/bootstrap.min.css");
  });

  server.on("/assets/bootstrap/js/bootstrap.min.js", HTTP_GET, [](AsyncWebServerRequest* request) {
    request->send(LittleFS, "/assets/bootstrap/js/bootstrap.min.js");
  });

  server.on("/assets/css/styles.min.css", HTTP_GET, [](AsyncWebServerRequest* request) {
    request->send(LittleFS, "/assets/css/styles.min.css");
  });

  server.on("/assets/fonts/Inter-9ebc94d3c77fd5d2da5c32867a6e10bf.woff2", HTTP_GET, [](AsyncWebServerRequest* request) {
    request->send(LittleFS, "/assets/fonts/10bf.woff2");
  });

  server.on("/assets/fonts/Inter-396ef5b9aadd406fff1fadda3447adb8.woff2", HTTP_GET, [](AsyncWebServerRequest* request) {
    request->send(LittleFS, "/assets/fonts/adb8.woff2");
  });

  server.on("/assets/fonts/Inter-da21e2a50eca13b79acef898ed518608.woff2", HTTP_GET, [](AsyncWebServerRequest* request) {
    request->send(LittleFS, "/assets/fonts/8608.woff2");
  });

  server.on("/assets/fonts/Inter-59bee25d5264d62b70eb26b456ed9252.woff2", HTTP_GET, [](AsyncWebServerRequest* request) {
    request->send(LittleFS, "/assets/fonts/9252.woff2");
  });

  server.on("/assets/fonts/Inter-9aaca75401cd5a476ff169996a7dbd74.woff2", HTTP_GET, [](AsyncWebServerRequest* request) {
    request->send(LittleFS, "/assets/fonts/bd74.woff2");
  });

  server.on("/assets/fonts/Inter-e35137e847da8b6772f9408648e42329.woff2", HTTP_GET, [](AsyncWebServerRequest* request) {
    request->send(LittleFS, "/assets/fonts/2329.woff2");
  });

  server.on("/assets/fonts/Inter-7e0cf2fff049385210eb883187001d6c.woff2", HTTP_GET, [](AsyncWebServerRequest* request) {
    request->send(LittleFS, "/assets/fonts/1d6c.woff2");
  });

  server.on("/assets/img/datalloger_logo.png", HTTP_GET, [](AsyncWebServerRequest* request) {
    request->send(LittleFS, "/assets/img/datalloger_logo.png");
  });

  server.on("/assets/js/script.min.js", HTTP_GET, [](AsyncWebServerRequest* request) {
    request->send(LittleFS, "/assets/js/script.min.js");
  });
}

// Função para gerar um valor aleatório para um cookie
String geraCookie() {
  // Declara uma variável String para armazenar o valor do cookie
  String cookieValue;
  // Declara uma constante para o tamanho do cookie
  const int qtdCaracteresParaCookie = 20;
  // Declara uma matriz de Strings com os caracteres que podem ser usados para gerar o cookie
  const String caracteres[] = { "0", "1", "2", "3", "4", "5", "6", "7", "8", "9",
                                "A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M",
                                "N", "O", "P", "Q", "R", "S", "T", "U", "V", "W", "X", "Y", "Z",
                                "a", "b", "c", "d", "e", "f", "g", "h", "i", "j", "k", "l", "m",
                                "n", "o", "p", "q", "r", "s", "t", "u", "v", "w", "x", "y", "z",
                                "!", "#", "$", "%", "&", "(", ")", "*", "+",
                                "-", ".", "/", "<", ">", "?", "@", "[", "]", "^", "_",
                                "`", "{", "|", "}", "~" };
  // Loop para gerar cada caractere do cookie
  for (int i = 0; i < qtdCaracteresParaCookie; i++) {
    // Gera um número aleatório para selecionar um caractere aleatório da matriz "caracteres"
    int position = random(0, sizeof(caracteres) / sizeof(String));
    // Adiciona o caractere selecionado à variável "cookieValue"
    cookieValue += caracteres[position];
  }
  // Retorna o valor do cookie gerado
  return cookieValue;
}

// Função que retorna o índice do usuário correspondente à chave do cookie passada como parâmetro
int getIdByCookieKey(String cookieKey) {
  for (int i = 0; i < qtdMaxCookiesArmazenados; i++) {     // Percorre o vetor de usuários
    if (auth.cookie[i] == cookieKey && cookieKey != "") {  // Verifica se o cookie na posição i é igual ao passado por parâmetro e se o parâmetro não é vazio
      return auth.idDoUser[i];                             // Retorna o índice do usuário
    }
  }
  return -1;  // Caso a chave do cookie não seja encontrada, retorna -1
}

DataUser getDataUser(String username, String password) {

  DataUser dataUser;

  dataUser.id = -1;

  if (username.length() != 0 && password.length() != 0) {



    bool devoContinuarLeituraArquivo = true;


    File root = LittleFS.open("/users");
    File file = root.openNextFile();
    while (file && devoContinuarLeituraArquivo) {
      if (!file.isDirectory()) {

        bool ehPrimeiraLinha = true;
        int countPosicao = 0;

        String id = "";
        String user = "";
        String name = "";
        String telefone = "";
        String pass = "";
        String tipo = "";
        String dataInscricao = "";

        while (file.available() && devoContinuarLeituraArquivo) {
          char caractere = file.read();


          if (caractere == '\n') {
            ehPrimeiraLinha = false;

            if (username == user && password == pass) {
              dataUser.id = id.toInt();
              dataUser.username = user;
              dataUser.nome = name;
              dataUser.telefone = telefone;
              dataUser.senha = pass;
              dataUser.tipo = tipo.toInt();
              dataUser.dataInscricao = dataInscricao;

              devoContinuarLeituraArquivo = false;  // para a leitura do arquivo
            }
          } else if (ehPrimeiraLinha == false && caractere == ';') {
            countPosicao++;
          } else if (ehPrimeiraLinha == false) {
            if (countPosicao == posicaoId) {
              id += caractere;
            } else if (countPosicao == posicaoUser) {
              user += caractere;
            } else if (countPosicao == posicaoNome) {
              name += caractere;
            } else if (countPosicao == posicaoTelefone) {
              telefone += caractere;
            } else if (countPosicao == posicaoPass) {
              pass += caractere;
            } else if (countPosicao == posicaoTipo) {
              tipo += caractere;
            } else if (countPosicao == posicaoDataInscricao) {
              dataInscricao += caractere;
            }
          }



          //- FIM READ FILE
        }
      }
      file = root.openNextFile();
    }
  }

  return dataUser;
}

DataUser getDataUser(int id) {

  DataUser dataUser;

  dataUser.id = -1;


  String idUser = "";
  String user = "";
  String name = "";
  String telefone = "";
  String pass = "";
  String tipo = "";
  String dataInscricao = "";




  int countPosicao = 0;

  bool devoContinuarLeituraArquivo = true;

  bool ehPrimeiraLinha = true;

  String path = "/users/";
  path += id;
  path += ".csv";

  File file = LittleFS.open(path);
  while (file.available()) {
    char caractere = file.read();
    if (caractere == '\n') {
      ehPrimeiraLinha = false;
      if (id == idUser.toInt() && idUser != "") {
        dataUser.id = idUser.toInt();
        dataUser.username = user;
        dataUser.nome = name;
        dataUser.telefone = telefone;
        dataUser.senha = pass;
        dataUser.tipo = tipo.toInt();
        dataUser.dataInscricao = dataInscricao;

        /*Serial.print("dataUser.id: ");
            Serial.println(dataUser.id);
            Serial.print("dataUser.username: ");
            Serial.println(dataUser.username);
            Serial.print("dataUser.nome: ");
            Serial.println(dataUser.nome);
            Serial.print("dataUser.telefone: ");
            Serial.println(dataUser.telefone);
            Serial.print("dataUser.senha: ");
            Serial.println(dataUser.senha);
            Serial.print("dataUser.tipo: ");
            Serial.println(dataUser.tipo);
            Serial.print("dataUser.dataInscricao: ");
            Serial.println(dataUser.dataInscricao);*/

        devoContinuarLeituraArquivo = false;  // para a leitura do arquivo
      }
    } else if (ehPrimeiraLinha == false && caractere == ';') {
      countPosicao++;
    } else if (ehPrimeiraLinha == false) {
      if (countPosicao == posicaoId) {
        idUser += caractere;
      } else if (countPosicao == posicaoUser) {
        user += caractere;
      } else if (countPosicao == posicaoNome) {
        name += caractere;
      } else if (countPosicao == posicaoTelefone) {
        telefone += caractere;
      } else if (countPosicao == posicaoPass) {
        pass += caractere;
      } else if (countPosicao == posicaoTipo) {
        tipo += caractere;
      } else if (countPosicao == posicaoDataInscricao) {
        dataInscricao += caractere;
      }
    }
  }

  return dataUser;
}



bool guardarCookie(String cookie, int id) {

  for (int i = 0; i < qtdMaxCookiesArmazenados; i++) {
    if (auth.cookie[i] == "") {
      auth.cookie[i] = cookie;
      auth.idDoUser[i] = id;
      auth.timeOfLogin[i] = millis();
      return true;
    }
  }
  return false;
}

void fazerLogout(String cookie) {
  for (int i = 0; i < qtdMaxCookiesArmazenados; i++) {
    if (auth.cookie[i] == cookie) {
      auth.cookie[i] = "";
      auth.idDoUser[i] = -1;
      auth.timeOfLogin[i] = 0;
      return;
    }
  }
}

String processor(const String& var, String cookies) {
  String telefoneCoordenador = getTelefoneCoordenador();
  String nomeCoordenador = getNomeCoordenador();
  String cookieTheme = getValorChaveFromCookie(cookies, "theme");
  String cookieThemeDevice = getValorChaveFromCookie(cookies, "themeDevice");
  String cookiekey = getValorChaveFromCookie(cookies, "key");

  if (var == "NAVBAR") {

    File file;
    int idUser = getIdByCookieKey(cookiekey);
    int tipoUser = getDataUser(idUser).tipo;
    if (tipoUser == userCoordenador || tipoUser == userInicial) {
      file = LittleFS.open("/elementos/navbarCoord.html");
    } else {
      file = LittleFS.open("/elementos/navbarCom.html");
    }

    if (!file || file.isDirectory()) {
      Serial.println("- failed to open file for reading. restart esp32...");
      delay(3000);
      ESP.restart();
    }

    String content = "";
    while (file.available()) {
      char caractere = file.read();
      content += caractere;
    }

    String element = getDivByIdHtml("navbar", content);

    if (rtcPerdeuAHora) {
      element += "<script>window.addEventListener('load',()=>{new bootstrap.Modal('#modal-set-datetime', {keyboard: false, backdrop: 'static'}).show();});</script>";
    }

    return element;
  } else if (var == "CONTAINER-MEU-PERFIL") {

    File file;
    int idUser = getIdByCookieKey(cookiekey);
    int tipoUser = getDataUser(idUser).tipo;
    if (tipoUser == userCoordenador || tipoUser == userInicial) {
      file = LittleFS.open("/elementos/meuperfilCoord.html");
    } else {
      file = LittleFS.open("/elementos/meuperfilCom.html");
    }

    if (!file || file.isDirectory()) {
      Serial.println("- failed to open file for reading. restart esp32...");
      delay(3000);
      ESP.restart();
    }

    String content = "";
    while (file.available()) {
      char caractere = file.read();
      content += caractere;
    }

    String element = getDivByIdHtml("meuperfil", content);
    if (tipoUser == userInicial) {
      element += "<script>window.addEventListener('load',()=>{showToastr('info', 'Cadastro do Usuário Coordenador', 'Como você acessou o sistema com as credenciais iniciais, você foi designado como usuário Coordenador. Preencha as informações no formulário da página e Salve as alterações para continuar.', '20000');});</script>";
    }

    if (rtcPerdeuAHora) {
      element += "<script>window.addEventListener('load',()=>{new bootstrap.Modal('#modal-set-datetime', {keyboard: false, backdrop: 'static'}).show();});</script>";
    }

    return element;
  } else if (var == "USERNAME") {
    int idUser = getIdByCookieKey(cookiekey);
    return getDataUser(idUser).username;
  } else if (var == "TELEFONE") {
    int idUser = getIdByCookieKey(cookiekey);
    String telefone = getDataUser(idUser).telefone;
    return telefone == "-" ? "" : telefone;
  } else if (var == "NOME") {
    int idUser = getIdByCookieKey(cookiekey);
    return getDataUser(idUser).nome;
  } else if (var == "DATA-INSCRICAO") {
    int idUser = getIdByCookieKey(cookiekey);
    return getDataUser(idUser).dataInscricao;
  } else if (var == "TELEFONE-COORDENADOR") {
    return telefoneCoordenador;
  } else if (var == "NOME-COORDENADOR") {
    if (telefoneCoordenador != "") {
      return nomeCoordenador;
    }
  } else if (var == "PLACA-CARRO") {
    return placaCarro;
  } else if (var == "PRE-SSID") {
    return preSsid;
  } else if (var == "SENHA-WIFI") {
    return senhaWifi;
  } else if (var == "THEME") {
    if (cookieTheme == "auto") {
      if (cookieThemeDevice == "dark" || cookieThemeDevice == "light") {
        return cookieThemeDevice;
      } else {
        return "auto";
      }
      return cookieTheme;
    } else if (cookieTheme == "dark" || cookieTheme == "light") {
      return cookieTheme;
    } else {
      return "auto";
    }
  }
  return String();
}

String getDivByIdHtml(String idHtml, String content) {

  String element;
  int indiceInicial, indiceFinal;

  String aPesquisar = "<div id=\"";
  aPesquisar += idHtml;
  aPesquisar += "\"";

  indiceInicial = content.indexOf(aPesquisar);

  aPesquisar = "<div id=\"";
  aPesquisar += idHtml;
  aPesquisar += "_fim\">";

  indiceFinal = content.indexOf(aPesquisar, indiceInicial);

  element = content.substring(indiceInicial, indiceFinal);

  return element;
}

String formataParaDoisDigitos(int number) {
  String str = "";
  if (number < 10) {
    str += "0";
  }
  str += String(number);
  return str;
}


String getTelefoneCoordenador() {

  DataUser data = getDataUser(0);

  if (data.telefone == "-") {
    return "";
  } else {
    return data.telefone;
  }
}

String getNomeCoordenador() {

  DataUser data = getDataUser(0);
  return data.nome;
}

bool usernameExiste(String usernameAConsultar, String usernameAtual) {

  bool existe = false;

  if (usernameAConsultar != usernameAtual) {


    bool devoContinuarLeituraArquivo = true;


    File root = LittleFS.open("/users");
    File file = root.openNextFile();
    while (file && devoContinuarLeituraArquivo) {
      if (!file.isDirectory()) {

        bool ehPrimeiraLinha = true;
        int countPosicao = 0;

        String id = "";
        String user = "";

        while (file.available() && devoContinuarLeituraArquivo) {
          char caractere = file.read();


          if (caractere == '\n') {
            ehPrimeiraLinha = false;

            if (usernameAConsultar == user && user != "") {
              existe = true;

              devoContinuarLeituraArquivo = false;  // para a leitura do arquivo
            }
          } else if (ehPrimeiraLinha == false && caractere == ';') {
            countPosicao++;
          } else if (ehPrimeiraLinha == false) {
            if (countPosicao == posicaoId) {
              id += caractere;
            } else if (countPosicao == posicaoUser) {
              user += caractere;
            }
          }

          //- FIM READ FILE
        }
      }
      file = root.openNextFile();
    }
  }
  return existe;
}

void alterarDadosUserById(int id, String usernameNovo, String nomeNovo, String telephoneNovo, String newPassword, int tipoNovo, String dataInscricaoNovo) {

  DataUser data = getDataUser(id);

  String path = "/users/";
  path += id;
  path += ".csv";

  LittleFS.remove(path);
  File file = LittleFS.open(path, FILE_WRITE);
  if (!file) {
    Serial.println("- não foi possível abrir o arquivo para gravação. Reiniciando o ESP32 em 5 segundos...");
    delay(5000);
    ESP.restart();
  }
  file.println("ID;USERNAME;NOME;TELEFONE;SENHA;TIPO;DATA_INSCRICAO");
  file.print(id);
  file.print(";");
  file.print(usernameNovo);
  file.print(";");
  file.print(nomeNovo);
  file.print(";");
  file.print(telephoneNovo);
  file.print(";");
  file.print(newPassword == "" ? data.senha : newPassword);
  file.print(";");
  file.print(tipoNovo == -1 ? data.tipo : tipoNovo);
  file.print(";");
  file.print(dataInscricaoNovo == "" ? data.dataInscricao : dataInscricaoNovo);
  file.println(";");
  file.close();
}

String getPlacaCarro() {
  String placa = "";
  File file = LittleFS.open("/placaCarro.txt");
  while (file.available()) {
    char c = file.read();
    placa += c;
  }
  return placa;
}

String getSenhaWifi() {
  String senha = "";
  File file = LittleFS.open("/senhaWiFi.txt");
  while (file.available()) {
    char c = file.read();
    senha += c;
  }
  return senha;
}

String getPreSsidWifi() {
  String preSsid = "";
  File file = LittleFS.open("/preSsid.txt");
  while (file.available()) {
    char c = file.read();
    preSsid += c;
  }
  return preSsid;
}

void setPrefixoSsid(String prefixoSsid) {
  File file = LittleFS.open("/preSsid.txt", FILE_WRITE);
  file.print(prefixoSsid);
  file.close();
}

void setPlacaSsid(String placaSsid) {
  File file = LittleFS.open("/placaCarro.txt", FILE_WRITE);
  file.print(placaSsid);
  file.close();
}

void setSsidWifi(String ssidWifi) {
  File file = LittleFS.open("/senhaWiFi.txt", FILE_WRITE);
  file.print(ssidWifi);
  file.close();
}

String getValorChaveFromCookie(String cookies, String chave) {
  String result = "";
  String aProcurar = chave;
  aProcurar += "=";
  int startIndex = cookies.indexOf(aProcurar);
  if (startIndex != -1) {                              // Se encontrar a string "key="
    startIndex += aProcurar.length();                  // Incrementa o índice para apontar para o início do valor do cookie
    int endIndex = cookies.indexOf(";", startIndex);   // Procura pelo caractere ';' para delimitar o fim do valor do cookie
    result = cookies.substring(startIndex, endIndex);  // Extrai o valor do cookie da string de cookies
  }
  return result;
}

void adicionarUsuario(String username, String nome, String telephone, String senha, int tipo, String dataInscricao) {
  String nextIndice = getNextIndiceUsers();
  setIndiceUsers(nextIndice.toInt());
  int id = nextIndice.toInt();
  String path = "/users/";
  path += id;
  path += ".csv";

  File file = LittleFS.open(path, FILE_WRITE);
  file.println("ID;USERNAME;NOME;TELEFONE;SENHA;TIPO;DATA_INSCRICAO");
  file.print(id);
  file.print(";");
  file.print(username);
  file.print(";");
  file.print(nome);
  file.print(";");
  file.print(telephone);
  file.print(";");
  file.print(senha);
  file.print(";");
  file.print(tipo);
  file.print(";");
  file.print(dataInscricao);
  file.println(";");
  file.close();
}

String getDataUsers() {
  String csv = "ID;USERNAME;NOME;TELEFONE;SENHA;TIPO;DATA_INSCRICAO";
  csv += "\n";
  File root = LittleFS.open("/users");
  File file = root.openNextFile();
  while (file) {

    if (!file.isDirectory() && strcmp(file.name(), "0.csv") != 0) {

      bool ehPrimeiraLinha = true;
      while (file.available()) {
        char caractere = file.read();


        if (caractere == '\n') {
          ehPrimeiraLinha = false;
        } else if (ehPrimeiraLinha == false) {
          csv += caractere;
        }
        //- FIM READ FILE
      }
      csv += "\n";
    }

    file = root.openNextFile();
  }
  return csv;
}

String getNextIndiceUsers() {
  String indice = "";
  File file = LittleFS.open("/indiceUsers.txt");
  while (file.available()) {
    char c = file.read();
    indice += c;
  }
  int nextIndice = indice.toInt();
  nextIndice++;
  return String(nextIndice);
}

void setIndiceUsers(int indice) {
  File file = LittleFS.open("/indiceUsers.txt", FILE_WRITE);
  file.print(String(indice));
  file.close();
}

void excluirUserById(int id) {
  if (id != 0) {
    String path = "/users/";
    path += id;
    path += ".csv";
    LittleFS.remove(path);
  }
}

void excluirTodosUsers() {
  File root = LittleFS.open("/users");
  File file = root.openNextFile();
  while (file) {
    String path = "";
    if (!file.isDirectory() && strcmp(file.name(), "0.csv") != 0) {
      path += "/users/";
      path += file.name();
    }

    file = root.openNextFile();
    if (path != "") {
      LittleFS.remove(path);
    }
  }
}

void addLogAtividade(String evento, String usuario, String detalhes, int tipo) {
  File file = LittleFS.open("/log-atividades.csv", FILE_APPEND);
  DateTime now = myRTC.now();
  String horario = formataParaDoisDigitos(now.day());
  horario += "/";
  horario += formataParaDoisDigitos(now.month());
  horario += "/";
  horario += String(now.year());
  horario += " ";
  horario += formataParaDoisDigitos(now.hour());
  horario += ":";
  horario += formataParaDoisDigitos(now.minute());
  horario += ":";
  horario += formataParaDoisDigitos(now.second());
  file.println(horario + ";" + evento + ";" + usuario + ";" + detalhes + ";" + (tipo != -1 ? String(tipo) : "-") + ";");
  file.close();
}

String getLogAtividade() {
  String logs = "";
  File file = LittleFS.open("/log-atividades.csv");
  while (file.available()) {
    char c = file.read();
    logs += c;
  }

  return logs;
}

void excluirTodosLogs() {
  File file = LittleFS.open("/log-atividades.csv", FILE_WRITE);
  file.println("HORARIO;EVENTO;USUARIO;DETALHES;TIPO");
  file.close();
}