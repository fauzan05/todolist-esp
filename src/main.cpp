#include <LittleFS.h>
#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <ArduinoJson.h>

ESP8266WebServer server(80);
String configFile = "/config.json";

struct Todo
{
  int id;
  String task;
  bool done;
};

DynamicJsonDocument doc(2048);

// Fungsi save config.json
void saveConfig()
{
  File file = LittleFS.open(configFile, "w");
  if (!file)
  {
    Serial.println("Failed to open file for writing");
    return;
  }
  serializeJsonPretty(doc, file);
  file.close();
}

// Fungsi load config.json
void loadConfig()
{
  if (LittleFS.exists(configFile))
  {
    File file = LittleFS.open(configFile, "r");
    if (file)
    {
      DeserializationError error = deserializeJson(doc, file);
      if (error)
      {
        Serial.println("Failed to read file, using default config");
      }
      file.close();
    }
  }
  else
  {
    doc["wifi"]["ssid"] = "ESP_Config_AP";
    doc["wifi"]["password"] = "12345678";
    doc.createNestedArray("todos");
    saveConfig();
  }
}

// API: GET semua todo
void handleGetTodos()
{
  server.send(200, "application/json", doc["todos"].as<String>());
}

// API: ADD todo
void handleAddTodo()
{
  if (server.hasArg("plain"))
  {
    DynamicJsonDocument body(512);
    deserializeJson(body, server.arg("plain"));

    JsonObject newTodo = doc["todos"].createNestedObject();
    newTodo["id"] = random(1000, 9999);
    newTodo["task"] = body["task"] | "";
    newTodo["done"] = false;

    saveConfig();
    server.send(200, "application/json", "{\"status\":\"added\"}");
  }
}

// API: UPDATE todo by id
void handleUpdateTodo()
{
  if (server.hasArg("id") && server.hasArg("plain"))
  {
    int id = server.arg("id").toInt();
    DynamicJsonDocument body(512);
    deserializeJson(body, server.arg("plain"));
    String newTask = body["task"] | "";

    JsonArray todos = doc["todos"].as<JsonArray>();
    for (int i = 0; i < (int)todos.size(); i++)
    {
      if (todos[i]["id"] == id)
      {
        todos[i]["task"] = newTask;
        saveConfig();
        server.send(200, "application/json", "{\"status\":\"updated\"}");
        return;
      }
    }
    server.send(404, "application/json", "{\"error\":\"not found\"}");
  }
}

// API: DELETE todo by id
void handleDeleteTodo()
{
  if (server.hasArg("id"))
  {
    int id = server.arg("id").toInt();
    JsonArray todos = doc["todos"].as<JsonArray>();

    for (int i = 0; i < (int)todos.size(); i++)
    {
      if (todos[i]["id"] == id)
      {
        todos.remove(i);
        saveConfig();
        server.send(200, "application/json", "{\"status\":\"deleted\"}");
        return;
      }
    }
    server.send(404, "application/json", "{\"error\":\"not found\"}");
  }
}

// Serve halaman HTML
void handleRoot()
{
  File file = LittleFS.open("/index.html", "r");
  if (!file)
  {
    server.send(500, "text/plain", "index.html not found");
    return;
  }
  server.streamFile(file, "text/html");
  file.close();
}

void setup()
{
  Serial.begin(115200);

  if (!LittleFS.begin())
  {
    Serial.println("Failed to mount file system");
    return;
  }

  loadConfig();

  WiFi.softAP(doc["wifi"]["ssid"].as<const char *>(), doc["wifi"]["password"].as<const char *>());
  Serial.println("AP started. Connect to WiFi: " + String(doc["wifi"]["ssid"].as<const char *>()));

  server.on("/", HTTP_GET, handleRoot);
  server.on("/api/todos", HTTP_GET, handleGetTodos);
  server.on("/api/todos", HTTP_POST, handleAddTodo);
  server.on("/api/todos", HTTP_PUT, handleUpdateTodo);
  server.on("/api/todos", HTTP_DELETE, handleDeleteTodo);

  server.begin();
  Serial.println("HTTP server started");
}

void loop()
{
  server.handleClient();
}
