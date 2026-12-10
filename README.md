# Sistema Embarcado de Baixo Custo com ESP32 para Monitoramento Energético e Térmico de Compressor Alternativo de Pistão

Repositório oficial contendo o firmware embarcado e as rotinas computacionais de pós-processamento desenvolvidos no âmbito do Trabalho de Conclusão de Curso (TCC) em **Tecnologia em Mecatrônica** pelo **Instituto Federal de Educação, Ciência e Tecnologia do Ceará (IFCE)**.

## Autor e Vínculo Institucional
* **Autor:** José Breno Mororó Bezerra
* **Curso:** Tecnologia em Mecatrônica Industrial
* **Instituição:** Instituto Federal de Educação, Ciência e Tecnologia do Ceará (IFCE)

## Visão Geral do Sistema
O protótipo realiza a aquisição não invasiva de grandezas elétricas e térmicas em um compressor alternativo de pistão em ambiente controlado de bancada, registrando as séries temporais localmente em cartão microSD (formato `.csv`) a uma taxa nominal de aquisição de **0,33 Hz** (intervalo de aproximadamente 3 s entre amostras).

### Arquitetura de Hardware
* **Microcontrolador:** ESP32 DevKit
* **Transdutor de Corrente Não Invasivo:** SCT-013-030 (com circuito de condicionamento analógico e divisor resistivo de *offset* DC)
* **Transdutor de Temperatura do Cabeçote:** DS18B20 à prova d'água (faixa nominal até $125\,^\circ\text{C}$, protocolo 1-Wire)
* **Transdutor Termo-Higrômetro Ambiental:** DHT11
* **Armazenamento e Interface:** Módulo leitor de cartão microSD (interface SPI) e display OLED 0,96" (interface I2C)

## Estrutura do Repositório
* `firmware_esp32.ino`: Código-fonte do firmware embarcado responsável pela leitura cíclica dos transdutores, cálculo da corrente eficaz ($I_{\text{RMS}}$), exibição local e gravação dos registros em formato CSV no cartão microSD.
* `analise_energetica.py`: Script em Python utilizado no pós-processamento dos logs experimentais (Ensaios E1 a E4), executando:
  1. Filtragem digital de ruídos impulsivos por mediana móvel de 3 pontos;
  2. Discriminação automática dos regimes operacionais entre **carga** ($I \ge 4,0\text{ A}$) e **alívio** ($I < 4,0\text{ A}$);
  3. Estimação da potência ativa média e integração numérica trapezoidal do consumo energético ($\text{kWh}$);
  4. Extração das estatísticas térmicas (média e pico máximo) e da duração média dos ciclos completos.

## Requisitos de Execução
* **Firmware (ESP32):** Arduino IDE ou PlatformIO com suporte à placa ESP32 e bibliotecas `OneWire`, `DallasTemperature`, `DHT`, `SD` e `Adafruit_SSD1306`.
* **Pós-processamento (Python 3.x):** Bibliotecas `numpy` e `pandas`.

## Licença
Este projeto está distribuído sob a licença **MIT** — consulte o arquivo `LICENSE` para mais detalhes.
