# Desenvolvimento de um Protótipo para Aquisição de Dados e Monitoramento do Desempenho e da Eficiência Energética de um Compressor Alternativo de Pistão

Repositório oficial contendo o firmware embarcado em C++ desenvolvido no âmbito do Trabalho de Conclusão de Curso (TCC) em **Tecnologia em Mecatrônica Industrial** pelo **Instituto Federal de Educação, Ciência e Tecnologia do Ceará (IFCE)**, Campus Fortaleza.

## Autor e Vínculo Institucional
* **Autor:** José Breno Mororó Bezerra
* **Curso:** Tecnologia em Mecatrônica Industrial
* **Instituição:** Instituto Federal de Educação, Ciência e Tecnologia do Ceará (IFCE) — Campus Fortaleza

## Visão Geral do Protótipo
O protótipo realiza a aquisição não invasiva de grandezas elétricas, térmicas e termodinâmicas em um compressor alternativo de pistão em ambiente controlado, registrando as séries temporais localmente em cartão microSD (formato `.csv`) a uma taxa nominal de aquisição de **0,33 Hz** (intervalo de 3 s entre amostras).

### Arquitetura de Hardware
* **Microcontrolador:** ESP32 DevKit V1
* **Transdutor de Corrente Não Invasivo:** SCT-013-030 (com circuito de condicionamento analógico e divisor resistivo simétrico de 10 kΩ para *offset* DC de 1,65 V)
* **Transdutor de Temperatura do Cabeçote:** DS18B20 à prova d'água (faixa nominal de −55 a +125 °C, protocolo 1-Wire)
* **Transdutor Termo-Higrômetro Ambiental:** DHT11
* **Armazenamento e Interface:** Módulo leitor de cartão microSD (interface SPI), display OLED 0,96" (interface I2C) e servidor web embarcado em modo *Access Point*

## Estrutura do Repositório
* `firmware_esp32.ino`: Código-fonte do firmware embarcado em C++ (máquina de estados finitos `STANDBY`, `CARGA` e `ALÍVIO`) responsável pela leitura cíclica dos transdutores, estimação dinâmica de *offset* DC, cálculo da corrente eficaz ($I_{\text{RMS}}$), classificação operacional pelo limiar de 4,0 A, atualização do display OLED e gravação dos registros em formato CSV no cartão microSD.

## Requisitos de Compilação
* **Ambiente:** Arduino IDE (ou PlatformIO) com suporte à placa **ESP32 DevKit V1**
* **Bibliotecas:** `OneWire`, `DallasTemperature`, `DHT`, `SD`, `Adafruit_GFX` e `Adafruit_SSD1306`

## Licença
Este projeto está distribuído sob a licença **MIT** — consulte o arquivo `LICENSE` para mais detalhes.
