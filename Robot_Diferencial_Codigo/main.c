/*
 * Robot_Diferencial_Codigo.c
 */ 

#define F_CPU 16000000L
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/delay.h>
#include <stdlib.h>

// Declaraciones
void configAll();
void setEmulatedPWM();
void switchDirection();
void turnLeft();
void turnRight();
void sendPulse();
uint16_t get_seed();

// Variable globales 
volatile uint8_t direction = 0; // (0 = Entrente; 1 = Atras)
volatile uint8_t leftStatus = 0; // (0 = Parte A; 1 = Parte B)
volatile uint8_t rightStatus = 0; // (0 = Parte A; 1 = Parte B)

volatile uint8_t motorSaveA1 = 0;
volatile uint8_t motorSaveA2 = 0;
volatile uint8_t motorSaveB1 = 0;
volatile uint8_t motorSaveB2 = 0;

volatile uint16_t start = 0;
volatile uint16_t end = 0;
volatile uint16_t pulse = 0;
volatile uint8_t flag = 0;

volatile float distance = 0;
volatile uint8_t turnStatus = 0;

// Velocidades globales
volatile uint8_t speedSlow = 52;
volatile uint8_t speedMedium = 128;
volatile uint8_t speedMax = 231;

// Velocidade Motores
volatile uint8_t speedMotorA1 = 0;
volatile uint8_t speedMotorA2 = 0;

volatile uint8_t speedMotorB1 = 0;
volatile uint8_t speedMotorB2 = 0;

int main(void){
	// Configurar Microcontrolador
	configAll();
	
    while(1){
		// Realizar medicion siempre que no este la rutina de giro
		if(turnStatus == 0){
			sendPulse();
			_delay_ms(10);
			distance = (pulse * 11) / 10; // Centimetros
		}
		
		// Determinar movimientos (Proteus == 13)
		if(distance <= 12){
			// Primera fase de giro
			if(turnStatus == 0){
				// Generar direccion aleatoria
				srand(get_seed());
				int r = rand() % 2;
				turnStatus = (r == 0) ? 1 : 2;
				distance = 50;
				
				// Reiniciar Timer 1
				TCCR1B &= ~((1<<CS12) | (1<<CS11) | (1<<CS10)); // Detener Timer 1
				TCNT1 = 0; // Limpiear Timer 1
				TCCR1B |= (1<<CS12) | (1<<CS10); // Reiniciar preescaler
				
				// Seleccionar Izquierda o Derecha
				switch(turnStatus){
					case 1:
						turnLeft();
						break;
						
					case 2:
						turnRight();
						break;
				}
			}
		}
		
		// Establecer PWM Emulado
		setEmulatedPWM();
    }
}

// Simulación "ruido" usando un timer
uint16_t get_seed(){
	// Desincronizar
	for (volatile uint32_t i = 0; i < 50000; i++);
	return TCNT0; // Valor de Timer como semilla
}

// Configurar timers, interrupciones y mas
void configAll(){
	// ---------------------- Configuracion PWM ----------------------
	// Salidas PWM Emuladas (PD0, PD1, PD2 y PD3)
	DDRD |= 1 << PIND0;
	DDRD |= 1 << PIND1;
	DDRD |= 1 << PIND2;
	DDRD |= 1 << PIND3;
	
	// Configuracion Timer 0 (No Inverso)
	TCCR0A |= (1 << COM0A1) | (0 << COM0A0);
	TCCR0A |= (1 << COM0B1) | (0 << COM0B0);
	
	// Fast PWM
	TCCR0A |= (1 << WGM01) | (1 << WGM00);
	
	// Maximo de PWM en 0XFF
	TCCR0B |= (0 << WGM02);
	
	// Preescalador de 1024
	TCCR0B |= (1 << CS02) | (0 << CS01)| (1 << CS00);
	
	// Velocidad por defecto
	speedMotorA1 = speedSlow;
	speedMotorA2 = 0;
	speedMotorB1 = speedSlow;
	speedMotorB2 = 0;
	
	// ---------------------- Configuracion Ultrasonico ----------------------
	// Configurar pines TRIG y ECHO
	DDRD |= (1 << PD7); // TRIG
	DDRB &= (1 << PB0); // ECHO
	
	// Habilitar TIMER 1 como CAPTURA, Cancelar Ruido y Flancos de subida
	TCCR1B |= (1 << ICNC1) | (1 << ICES1) | (1 << CS12) | (0 << CS11) | (1 << CS10);
	TIFR1 = 1 << ICF1;
	TIMSK1 |= (1 << ICIE1);
	TIMSK1 |= (1 << TOIE1);
	
	TCCR1B &= ~((1<<CS12) | (1<<CS11) | (1<<CS10)); // Detener Timer 1
	TCNT1 = 0; // Limpiear Timer 1
	TCCR1B |= (1<<CS12) | (1<<CS10); // Reiniciar preescaler
	
	// Configurar pines PC0 a PC5 como entrada Pull-Up (Interrupciones)
	DDRC &= ~((1 << PC0) | (1 << PC1) | (1 << PC2) | (1 << PC3) | (1 << PC4) | (1 << PC5));
	PORTC |= (1 << PC0) | (1 << PC1) | (1 << PC2) | (1 << PC3) | (1 << PC4) | (1 << PC5);
	
	// Mascara de Interrupciones por cambio
	PCMSK1 |= (1 << PCINT8) | (1 << PCINT9) | (1 << PCINT10) | (1 << PCINT11) | (1 << PCINT12) | (1 << PCINT13);
	
	// Activar interrupciones del Puerto C
	PCICR |= (1 << PCIE1);
	sei();
}

// Overflow Timer 1
ISR(TIMER1_OVF_vect){
	// Seleccionar Izquierda o Derecha
	switch(turnStatus){
		case 1:
			turnLeft();
			break;
		
		case 2:
			turnRight();
			break;
	}
	turnStatus = 0;
}

// Interrupciones de los Pines PC0 a PC5
ISR(PCINT1_vect){
	// Leer Puerto C
	_delay_ms(60);
	uint8_t portStatus = PINC;

	// PC0 en 0 Logico (Lento = 20% PWM)
	if(!(portStatus & (1 << PC0))){
		if(direction == 0){ // Enfrente
			speedMotorA1 = speedSlow;
			speedMotorA2 = 0;
			speedMotorB1 = speedSlow;
			speedMotorB2 = 0;
		}else{ // Atras
			speedMotorA1 = 0;
			speedMotorA2 = speedSlow;
			speedMotorB1 = 0;
			speedMotorB2 = speedSlow;
		}
	}

	// PC1 en 0 Logico (Normal = 50% PWM)
	if(!(portStatus & (1 << PC1))){
		if(direction == 0){ // Enfrente
			speedMotorA1 = speedMedium;
			speedMotorA2 = 0;
			speedMotorB1 = speedMedium;
			speedMotorB2 = 0;
		}else{ // Atras
			speedMotorA1 = 0;
			speedMotorA2 = speedMedium;
			speedMotorB1 = 0;
			speedMotorB2 = speedMedium;
		}
	}

	// PC2 en 0 Logico (Rapido = 90% PWM)
	if(!(portStatus & (1 << PC2))){
		if(direction == 0){ // Enfrente
			speedMotorA1 = speedMax;
			speedMotorA2 = 0;
			speedMotorB1 = speedMax;
			speedMotorB2 = 0;
		}else{ // Atras
			speedMotorA1 = 0;
			speedMotorA2 = speedMax;
			speedMotorB1 = 0;
			speedMotorB2 = speedMax;
		}
	}
	
	// Cambiar entre Enfrente / Atras
	if(!(portStatus & (1 << PC3))){
		switchDirection();
	}
	
	// Rutina de giro Izquierda / 90° (Testing)
	if(!(portStatus & (1 << PC4))){
		turnLeft();
	}
	
	// Rutina de giro Derecha / -90° (Testing)
	if(!(portStatus & (1 << PC5))){
		turnRight();
	}
}

// Interrupcion para medir tiempo en alto
ISR(TIMER1_CAPT_vect){
	if(flag == 0){
		start = ICR1; // Tiempo de inicio
		TCCR1B &= ~(1<<ICES1); // Cambiar a flanco descendente
		flag = 1;
	}else{
		end = ICR1;  // Tiempo final
		pulse = end - start; // Ancho del pulso
		TCCR1B |= (1<<ICES1); // Regresar flanco ascendente
		flag = 0;
	}
}

// Establecer PWM Emulados
void setEmulatedPWM(){
	// Establecer PWM en PD0 (Motor 1)
	if(TCNT0 > speedMotorA1){
		PORTD &= ~(1 << PIND0);
	}else{
		PORTD |= (1 << PIND0);
	}
	
	// Establecer PWM en PD1 (Motor 1)
	if(TCNT0 > speedMotorA2){
		PORTD &= ~(1 << PIND1);
	}else{
		PORTD |= (1 << PIND1);
	}
	
	// Establecer PWM en PD2 (Motor 2)
	if(TCNT0 > speedMotorB1){
		PORTD &= ~(1 << PIND2);
	}else{
		PORTD |= (1 << PIND2);
	}
	
	// Establecer PWM en PD3 (Motor 2)
	if(TCNT0 > speedMotorB2){
		PORTD &= ~(1 << PIND3);
	}else{
		PORTD |= (1 << PIND3);
	}
}

// Cambiar entre velocidaes
void switchDirection(){
	if(direction == 0){
		direction = 1; // Direccion atras
		
		// Guardar velocidades
		uint8_t speedA = speedMotorA1;
		uint8_t speedB = speedMotorB1;
		
		// Detener motores
		speedMotorA1 = 0;
		speedMotorB1 = 0;
		_delay_ms(500);
		
		// Establecer velocidad
		speedMotorA2 = speedA;
		speedMotorB2 = speedB;
		
	}else{
		direction = 0; // Direccion Enfrente
		
		// Guardar velocidades
		uint8_t speedA = speedMotorA2;
		uint8_t speedB = speedMotorB2;
		
		// Detener motores
		speedMotorA2 = 0;
		speedMotorB2 = 0;
		_delay_ms(500);
		
		// Establecer velocidad
		speedMotorA1 = speedA;
		speedMotorB1 = speedB;
	}
}

// Rutina de giro Izquierda / 90°
void turnLeft(){
	// Estados de giro
	if(leftStatus == 0){ // Parte A
		leftStatus = 1;
		// Establecer direccion enfrente
		direction = 0;
		
		// Guardar estados de motores
		motorSaveA1 = speedMotorA1;
		motorSaveA2 = speedMotorA2;
		motorSaveB1 = speedMotorB1;
		motorSaveB2 = speedMotorB2;
		
		// Detener motores
		speedMotorA1 = 0;
		speedMotorA2 = 0;
		speedMotorB1 = 80;
		speedMotorB2 = 0;
		
	}else{ // Parte B
		leftStatus = 0;
		
		// Reestablecer motores
		speedMotorA1 = motorSaveA1;
		speedMotorA2 = motorSaveA2;
		speedMotorB1 = motorSaveB1;
		speedMotorB2 = motorSaveB2;
	}
}

// Rutina de giro Derecha / -90°
void turnRight(){
	// Estados de giro
	if(rightStatus == 0){ // Parte A
		rightStatus = 1;
		// Establecer direccion enfrente
		direction = 0;
		
		// Guardar estados de motores
		motorSaveA1 = speedMotorA1;
		motorSaveA2 = speedMotorA2;
		motorSaveB1 = speedMotorB1;
		motorSaveB2 = speedMotorB2;
		
		// Detener motores
		speedMotorA1 = 80;
		speedMotorA2 = 0;
		speedMotorB1 = 0;
		speedMotorB2 = 0;
		
	}else{ // Parte B
		rightStatus = 0;
		
		// Reestablecer motores
		speedMotorA1 = motorSaveA1;
		speedMotorA2 = motorSaveA2;
		speedMotorB1 = motorSaveB1;
		speedMotorB2 = motorSaveB2;
	}
}

// Enviar pulso a TRIGGER
void sendPulse(){
	PORTD &= ~(1 << PD7);
	_delay_us(2);

	PORTD |= (1 << PD7);
	_delay_us(10);

	PORTD &= ~(1 << PD7);
}