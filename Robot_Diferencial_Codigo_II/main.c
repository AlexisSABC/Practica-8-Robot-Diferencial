/*
 * Robot_Diferencial_Codigo_II.c
 */ 

#define F_CPU 16000000L
#include <avr/io.h>
#include <avr/interrupt.h>
#include <util/delay.h>
#include <stdlib.h>

// Declaraciones
void configureAll();
void setPWM();
void saveSpeed();
void stopSpeed();
void setDirection();
void restoreSpeed();

void setFront();
void setBack();

void setSlowSpeed();
void setMediumSpeed();
void setMaxSpeed();

void turnLeft();
void turnRight();

void selectTurn();

void sendPulse();

// Velocidades
volatile uint8_t speedSlow = 60;
volatile uint8_t speedMedium = 150;
volatile uint8_t speedMax = 250;

// Guardado de velocidades
volatile uint8_t motorSaveA1 = 0;
volatile uint8_t motorSaveA2 = 0;

volatile uint8_t motorSaveB1 = 0;
volatile uint8_t motorSaveB2 = 0;

// Velocidade Motores
volatile uint8_t speedMotorA1 = 0;
volatile uint8_t speedMotorA2 = 0;

volatile uint8_t speedMotorB1 = 0;
volatile uint8_t speedMotorB2 = 0;

uint8_t random1or2();

// Banderas
volatile uint8_t portCFlag = 0;
volatile uint8_t directionFlag = 0; // 0 = Enfrente ; 1 = Atras

// Control de distancia
volatile uint16_t start = 0;
volatile uint16_t end = 0;
volatile uint16_t pulse = 0;
volatile uint8_t flag = 0;
volatile float distance = 0;

volatile uint8_t first = 0;
uint8_t nearZone = 0;

int main(void){
	// Configurar microcontrolador
	configureAll();
	
	srand(TCNT1 ^ TCNT0);
	
	// Velocidad por defecto
	speedMotorA1 = speedSlow;
	speedMotorA2 = 0;
	speedMotorB1 = speedSlow;
	speedMotorB2 = 0;
	
	// Ejecutar
    while (1){
		// Realizar medicion
		sendPulse();
		distance = (pulse * 11) / 10;
		
		// Descartar medicion
		if(pulse == 0){
			continue;
		}

		// Calcular medicion
		distance = (pulse * 11) / 10;

		// Ejecutar solo una vez
		if(distance <= 16){
			if(!nearZone){
				selectTurn();
				nearZone = 1;
			}
		} else {
			nearZone = 0;
		}
		
		// Realizar acciones del Puerto C
		if(portCFlag == 1){
			cli();
			// Rutina Adelante Atras
			if(!(PINC & (1 << PC0))){ // Adelante
				setDirection();
			}

			// Lento = 20% PWM
			if(!(PINC & (1 << PC1))){
				stopSpeed();
				setSlowSpeed();
			}

			// Normal = 50% PWM
			if(!(PINC & (1 << PC2))){
				stopSpeed();
				setMediumSpeed();
			}

			// Rapido = 90% PWM
			if(!(PINC & (1 << PC3))){
				stopSpeed();
				setMaxSpeed();
			}
			
			// Rutina de giro Izquierda / 90° (Testing)
			if(!(PINC & (1 << PC4))){
				saveSpeed();
				stopSpeed();
				turnLeft();
			}
			
			// Rutina de giro Derecha / -90° (Testing)
			if(!(PINC & (1 << PC5))){
				saveSpeed();
				stopSpeed();
				turnRight();
			}
			
			portCFlag = 0;
			sei();
		}
		
		// Establecer PWM
		setPWM();
    }
}

// Interrupciones de los Pines PC0 a PC5
ISR(PCINT1_vect){
	_delay_ms(10);
	portCFlag = 1;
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

// Configurar Microcontrolador
void configureAll(){
	// ---------------------- Configuracion PWM ----------------------
	// Salidas PWM Emuladas (PD0, PD1, PD5 y PD6)
	DDRD |= (1 << PD0);
	DDRD |= (1 << PD1);
	DDRD |= (1 << PD5);
	DDRD |= (1 << PD6);
	
	// Configuracion Timer 0 (No Inverso)
	TCCR0A |= (1 << COM0A1) | (0 << COM0A0);
	TCCR0A |= (1 << COM0B1) | (0 << COM0B0);
	
	// Fast PWM
	TCCR0A |= (1 << WGM01) | (1 << WGM00);
	
	// Maximo de PWM en 0XFF
	TCCR0B |= (0 << WGM02);
	
	// Preescalador de 1024
	TCCR0B |= (1 << CS02) | (0 << CS01)| (1 << CS00);
	
	// ---------------------- Configuracion Timer 1 ----------------------
	// Configurar pines TRIG y ECHO
	DDRD |= (1 << PD7); // TRIG
	DDRB &= (1 << PB0); // ECHO
	
	// Habilitar TIMER 1 como CAPTURA, Calcelar Ruido y Flancos de subida
	TCCR1B |= (1 << ICNC1) | (1 << ICES1) | (1 << CS12) | (0 << CS11) | (1 << CS10);
	TIFR1 = 1 << ICF1;
	TIMSK1 |= (1 << ICIE1);
	
	// Configurar entradas para cambio de modo (PD2 y PD3)
	DDRD &= ~(1 << PD2);
	DDRD &= ~(1 << PD3);
	PORTD |= (1 << PD2) | (1 << PD3); // Activar pull-up

	// Interrupciones externas
	EIMSK |= (1 << INT0) | (1 << INT1); // Habilitar INT0 e INT1
	
	// ---------------------- Interrupciones Especiales ----------------------
	// Configurar pines PC0 a PC5 como entrada Pull-Up (Interrupciones)
	DDRC &= ~((1 << PC0) | (1 << PC1) | (1 << PC2) | (1 << PC3) | (1 << PC4) | (1 << PC5));
	PORTC |= (1 << PC0) | (1 << PC1) | (1 << PC2) | (1 << PC3) | (1 << PC4) | (1 << PC5);
	
	// Mascara de Interrupciones por cambio
	PCMSK1 = (1 << PCINT8) | (1 << PCINT9) | (1 << PCINT10) | (1 << PCINT11) | (1 << PCINT12) | (1 << PCINT13);
	
	// Activar interrupciones del Puerto C
	PCICR |= (1 << PCIE1);
	sei();
}

// Establecer PWM simulado
void setPWM(){
	// Establecer PWM en OCR0B (Motor 1)
	OCR0B = speedMotorA1;
	
	// Establecer PWM en OCR0A (Motor 1)
	OCR0A = speedMotorA2;
	
	// Establecer PWM en PD0 (Motor 2)
	if(TCNT0 > speedMotorB1){
		PORTD &= ~(1 << PD0);
	}else{
		PORTD |= (1 << PD0);
	}
	
	// Establecer PWM en PD1 (Motor 2)
	if(TCNT0 > speedMotorB2){
		PORTD &= ~(1 << PD1);
	}else{
		PORTD |= (1 << PD1);
	}
}

// Guardar estados de los motores y detenerlos
void saveSpeed(){
	// Guardar estados
	motorSaveA1 = speedMotorA1;
	motorSaveA2 = speedMotorA2;
	motorSaveB1 = speedMotorB1;
	motorSaveB2 = speedMotorB2;
}

// Establecer direccion
void setDirection(){
	if(directionFlag == 1){
		saveSpeed();
		stopSpeed();
		setFront();
	}else{  // Atras
		saveSpeed();
		stopSpeed();
		setBack();
	}
}

// Seleccionar direccion
void selectTurn(){
	// Semilla aleatoria y generar
	uint8_t n = (rand() % 2) + 1;
	
	// Rutina
	if(n == 1){ // Izquierda
		_delay_ms(20);
		saveSpeed();
		stopSpeed();
		turnLeft();
		
	}else{ // Derecha
		_delay_ms(20);
		saveSpeed();
		stopSpeed();
		turnRight();
	}
}

// Detener motores
void stopSpeed(){
	// Detener motores
	speedMotorA1 = 0;
	speedMotorA2 = 0;
	speedMotorB1 = 0;
	speedMotorB2 = 0;
	
	TCNT0 = 0;
	setPWM();
	_delay_ms(1500);
}

// Avanzar enfrente
void setFront(){
	speedMotorA1 = motorSaveA2;
	speedMotorB1 = motorSaveB2;
	
	// Establecer
	_delay_ms(10);
	TCNT0 = 0;
	setPWM();
	directionFlag = 0;
}

// Avanzar atras
void setBack(){
	speedMotorA2 = motorSaveA1;
	speedMotorB2 = motorSaveB1;
	
	// Establecer
	_delay_ms(10);
	TCNT0 = 0;
	setPWM();
	directionFlag = 1;
}

// Establecer velocidad lenta
void setSlowSpeed(){
	// Cambiar velocidad
	if(directionFlag == 0){
		speedMotorA1 = speedSlow;
		speedMotorB1 = speedSlow;
	}else{
		speedMotorA2 = speedSlow;
		speedMotorB2 = speedSlow;
	}
	
	// Establecer
	_delay_ms(10);
	TCNT0 = 0;
	setPWM();
}

// Establecer velocidad media
void setMediumSpeed(){
	// Cambiar velocidad
	if(directionFlag == 0){
		speedMotorA1 = speedMedium;
		speedMotorB1 = speedMedium;
	}else{
		speedMotorA2 = speedMedium;
		speedMotorB2 = speedMedium;
	}
	
	// Establecer
	_delay_ms(10);
	TCNT0 = 0;
	setPWM();
}

// Establecer velocidad maxima
void setMaxSpeed(){
	// Cambiar velocidad
	if(directionFlag == 0){
		speedMotorA1 = speedMax;
		speedMotorB1 = speedMax;
	}else{
		speedMotorA2 = speedMax;
		speedMotorB2 = speedMax;
	}
	
	// Establecer
	_delay_ms(10);
	TCNT0 = 0;
	setPWM();
}

// Restarurar velocidades
void restoreSpeed(){
	speedMotorA1 = motorSaveA1;
	speedMotorA2 = motorSaveA2;
	speedMotorB1 = motorSaveB1;
	speedMotorB2 = motorSaveB2;
	
	// Establecer
	_delay_ms(10);
	TCNT0 = 0;
	setPWM();
}

// Rutina de giro a la izquierda
void turnLeft(){
	// Girar motor en sentido contrario
	speedMotorA2 = 40;
	
	_delay_ms(10);
	TCNT0 = 0;
	setPWM();
	
	// Detener motores
	_delay_ms(1000);
	stopSpeed();
	
	// Restaurar motores
	_delay_ms(1000);
	restoreSpeed();
}

// Rutina de giro a la derecha
void turnRight(){
	// Girar motor en sentido contrario
	speedMotorA1 = 40;
	
	_delay_ms(10);
	TCNT0 = 0;
	setPWM();
	
	// Detener motores
	_delay_ms(1000);
	stopSpeed();
	
	// Restaurar motores
	_delay_ms(1000);
	restoreSpeed();
}

// Enviar pulso a TRIGGER
void sendPulse(){
	PORTD &= ~(1 << PD7);
	_delay_us(2);

	PORTD |= (1 << PD7);
	_delay_us(10);

	PORTD &= ~(1 << PD7);
}