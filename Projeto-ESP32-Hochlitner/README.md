# Projeto Datalloger ESP32 Hochlitner
## Instalação do Projeto:
1. Instale as bibliotecas necessárias: 
	- [ESPAsyncWebServer](https://github.com/me-no-dev/ESPAsyncWebServer/);
	- [AsyncTCP](https://github.com/me-no-dev/AsyncTCP) (com dependência de ESPAsyncWebServer);
	- [RTClib](https://github.com/adafruit/RTClib/).

2. Faça upload do sistema de arquivos LittleFS:
	- Caso não tenha o plugin de upload de LitteFS na IDE Arduino 1.8.x, faça a instalação a partir de [github.com/lorol/arduino-esp32littlefs-plugin](https://github.com/lorol/arduino-esp32littlefs-plugin) (orientações de instalação do plugin [aqui](https://github.com/lorol/arduino-esp32littlefs-plugin?tab=readme-ov-file#installation));
	- Com o plugin na IDE Arduino, abra o sketch te enviado e clique em Ferramentas -> ESP32 LittleFS Data Upload (necessário Monitor Serial estar fechado).

![image](https://github.com/MicSG-dev/Projeto-Datalloger-ESP32-Hochlitner/assets/71986598/93e5e68c-7c0c-4b2b-a52b-8d3bbccb3efa)


3. [OPCIONAL] Dentro do sketch, se desejar alterar o link de acesso criado pelo mDNS, altere a variável servername (localizada na linha 48). O atual é "MONITOR_CO_dB". 
 ```
 //LittleFS.remove("/users/0.csv");
```

4. [OPCIONAL] Dentro do sketch, se desejar alterar as credenciais do usuário inicial (assim que o ESP32 iniciar o sistema pela primeira vez, o usuário inicial é usado para configurar o usuário Coordenador):
-  altere o username na linha 222 (atual é admin):
```
file.print("admin");
```
  - altere a senha na linha 228 (atual é admin456789): 
```
file.print("admin456789");
```

5. [OPCIONAL] Dentro do sketch, se desejar alterar o SSID do WiFi, altere a placa de Carro (o SSID, neste projeto, é formado pelo prefixo + placa de carro) na linha 244 (atual é PLACA):
```
file.print("PLACA");
```
6. Dentro do sketch, se desejar alterar o SSID do WiFi, altere também o prefixo (o SSID, neste projeto, é formado pelo prefixo + placa de carro) na linha 264 (atual é Logger_dB_CO_):
```
file.print("Logger_dB_CO_");
```
8. [OPCIONAL] Dentro do sketch, se desejar alterar a senha do WiFi, altere a linha 254 (atual é 123456789):
```
file.print("123456789");
```

- **Nota**: Caso tenha alterado qualquer dado de configuração inicial após a primeira execução do sketch pelo ESP32, é necessário apagar o arquivo referente à configuração modificada. Para isso, para cada arquivo de configuração modificado, adicione a seguinte linha no sketch e execute no ESP32 uma vez, após isso remova o(s) comando(s):
```
LittleFS.remove("/CAMINHO-DO-ARQUIVO-DE-CONFIGURAÇÃO");
```

9. Faça upload do Sketch para o ESP32.

## Instruções de Operação do Projeto
1. Ao iniciar o ESP32 com o sketch feito upload, conecte-se ao WiFI do Access Point (AP) criado pelo ESP32 (na primeira execução, o SSID é Logger_dB_CO_PLACA e a senha é 123456789) acesse a página de login através de um dos seguintes links:
- [http://192.168.4.1/](http://192.168.4.1/) OU
- [http://monitor_co_db.local/](http://monitor_co_db.local/).

2. Insira as credenciais de acesso (na primeira execução do sistema, o username é admin e a senha é admin456789):
![image](https://github.com/MicSG-dev/Projeto-Datalloger-ESP32-Hochlitner/assets/71986598/1e17f402-7ea4-4732-b0a5-7cf4fa448049)

3. Na primeira execução do sistema, será solicitado que você altere seus dados:
![image](https://github.com/MicSG-dev/Projeto-Datalloger-ESP32-Hochlitner/assets/71986598/b1029f4b-d7ae-4d99-ace6-f2b20e037459)

4. Após esta configuração do sistema, você já pode ter acesso completo ao sistema:
- [COORDENADOR e COMUM] Dados do Datalloger: Veja os dados em tempo real dos sensores e também faça download do arquivo do Datalloger do cartão SD em:
  - [http://192.168.4.1/dados-datalloger.html](http://192.168.4.1/dados-datalloger.html) OU
  - [http://monitor_co_db.local/dados-datalloger.html](http://monitor_co_db.local/dados-datalloger.html).
  ![image](https://github.com/MicSG-dev/Projeto-Datalloger-ESP32-Hochlitner/assets/71986598/8a60e615-420c-4fa5-8e77-694750960d12)

- [COORDENADOR] Gerenciar usuários: Veja a lista de usuários tipo Comum e seus dados, além de poder editar dados, excluir usuários, fazer backup de usuários e adicionar novos usuários (**IMPORTANTE**: ao fazer upload do sistema de arquivos LittleFS no ESP32, todos dados são apagados. Por isso existe a opção de fazer backup de usuários antes de qualquer novo upload através do plugin Arduino IDE). Disponível através de um dos seguintes links:
  - [http://192.168.4.1/gerenciar-usuarios.html](http://192.168.4.1/gerenciar-usuarios.html) OU
  - [http://monitor_co_db.local/gerenciar-usuarios.html](http://monitor_co_db.local/gerenciar-usuarios.html).
![image](https://github.com/MicSG-dev/Projeto-Datalloger-ESP32-Hochlitner/assets/71986598/40cae8ad-ba55-40d5-b073-5f571a57b45c)

- [COORDENADOR] Log de Atividades: Veja a lista em tempo real de logs de atividades para maior segurança do sistema e também faça backup dos logs (**IMPORTANTE**: ao fazer upload do sistema de arquivos LittleFS no ESP32, todos dados são apagados. Por isso existe a opção de fazer backup de logs antes de qualquer novo upload através do plugin Arduino IDE). Disponível através de um dos seguintes links:
  - [http://192.168.4.1/log-atividades.html](http://192.168.4.1/log-atividades.html) OU
  - [http://monitor_co_db.local/log-atividades.html](http://monitor_co_db.local/log-atividades.html).
![image](https://github.com/MicSG-dev/Projeto-Datalloger-ESP32-Hochlitner/assets/71986598/8cd7f8a7-aca5-4812-9a41-cb1eee8f6d1b)

- [COORDENADOR] Configurações do Datalloger: Altere configurações de WiFi AP e de tempo do RTC. Disponível através de um dos seguintes links:
  - [http://192.168.4.1/configuracoes.html](http://192.168.4.1/configuracoes.html) OU
  - [http://monitor_co_db.local/configuracoes.html](http://monitor_co_db.local/configuracoes.html).
![image](https://github.com/MicSG-dev/Projeto-Datalloger-ESP32-Hochlitner/assets/71986598/cbcd6878-cea4-46d2-9770-87945250b515)

- [COORDENADOR] Meu Perfil: Veja e altere seus dados cadastrais de Coordenador. Disponível através de um dos seguintes links:
  - [http://192.168.4.1/meu-perfil.html](http://192.168.4.1/meu-perfil.html) OU
  - [http://monitor_co_db.local/meu-perfil.html](http://monitor_co_db.local/meu-perfil.html).
 
![image](https://github.com/MicSG-dev/Projeto-Datalloger-ESP32-Hochlitner/assets/71986598/95ee1afc-4865-4a3f-a23a-d4781d8676b5)

- [COMUM] Meu Perfil: Veja e Solicite alterações de seus dados cadastrais. Disponível através de um dos seguintes links:
  - [http://192.168.4.1/meu-perfil.html](http://192.168.4.1/meu-perfil.html) OU
  - [http://monitor_co_db.local/meu-perfil.html](http://monitor_co_db.local/meu-perfil.html).
  
![image](https://github.com/MicSG-dev/Projeto-Datalloger-ESP32-Hochlitner/assets/71986598/f97901f3-f9e8-48e5-8a7b-33edf92888e0)