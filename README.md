# Solar Farm Monitoring System with Predictive Anomaly Detection

An end-to-end IoT and embedded systems solution designed to monitor solar farm parameters in real-time and predict environmental or operational anomalies. The system utilizes a multi-node architecture to collect sensor data over a robust wireless network and processes it for predictive analytics.

## 🏗️ System Architecture

The project features a modular Master-Slave deployment strategy targeting localized sensor telemetry and centralized data aggregation:

* **Slave Node (Sensor Telemetry):** Responsible for interfacing with localized sensors (voltage, current, temperature, irradiance), processing raw data, and handling low-power states.
* **Master Node (Data Aggregator):** Aggregates incoming data packets from multiple Slave Nodes, executes initial filtering, and handles uplink data formatting for local storage or cloud ingestion dashboards.
* **Hardware Design:** Custom-engineered PCB layouts optimized for noise immunity, power regulation, and reliable RF/wireless signal integrity.

---

## 📂 Repository Structure

```text
├── Master_Node/          # STM32 firmware for the central aggregator node
│   ├── Core/             # Application source (Src) and headers (Inc)
│   ├── Drivers/          # HAL and hardware-specific abstraction layers
│   └── *.ioc             # STM32CubeIDE hardware configuration file
│
├── Slave_Node/           # STM32 firmware for remote telemetry sensor nodes
│   ├── Core/             # Sensor polling and communication logic
│   └── Drivers/          # Peripheral initialization drivers
│
└── pcb_design/           # Hardware schematics and manufacturing files
    ├── *.kicad_sch       # Schematic capture source files
    ├── *.kicad_pcb       # Multi-layer PCB layout routing
    └── gerbers/          # Production-ready Gerber and drill data files
