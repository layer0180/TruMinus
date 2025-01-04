type: vertical-stack
cards:
  - show_name: true
    show_icon: true
    type: button
    tap_action:
      action: toggle
    entity: input_boolean.truma_ctrl
    icon: mdi:radiator
    icon_height: 40px
  - type: vertical-stack
    cards:
      - type: horizontal-stack
        cards:
          - show_name: true
            show_icon: true
            type: button
            name: HotWater
            tap_action:
              action: toggle
            entity: input_boolean.truma_water_switch
            show_state: true
          - type: button
            name: eco
            tap_action:
              action: toggle
            entity: input_boolean.truma_water_eco
            show_name: true
            show_icon: true
          - type: button
            name: hot
            tap_action:
              action: toggle
            entity: input_boolean.truma_water_hot
            show_name: true
            show_icon: true
          - type: button
            name: boost
            tap_action:
              action: toggle
            entity: input_boolean.truma_water_boost
            show_name: true
            show_icon: true
      - type: horizontal-stack
        cards:
          - type: entity
            entity: sensor.trumawassertemp
            name: Wasser °C
          - show_name: true
            show_icon: true
            type: button
            tap_action:
              action: toggle
            entity: input_boolean.truma_water_autooff
            icon: mdi:thermometer-auto
            icon_height: 40px
            name: AutoOff
  - type: horizontal-stack
    cards:
      - type: thermostat
        entity: climate.truma
        name: Raumheizung
  - type: gauge
    entity: sensor.trumaraumtemp
    name: Raumtemperatur
    unit: °C
  - type: horizontal-stack
    cards:
      - show_name: false
        show_icon: true
        type: button
        name: FAN
        tap_action:
          action: toggle
        entity: input_boolean.truma_fan_mode
        show_state: true
        icon: mdi:fan
        icon_height: 60px
  - type: horizontal-stack
    cards:
      - show_name: true
        show_icon: true
        show_state: true
        type: glance
        entities:
          - entity: sensor.trumastatus
            name: Status
          - entity: sensor.trumavoltage
            icon: m
            name: Voltage
          - entity: sensor.trumaerror
            icon: m
            name: Error
        columns: 3
        title: Status
grid_options:
  columns: 12
  rows: 1
