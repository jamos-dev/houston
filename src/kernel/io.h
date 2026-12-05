/* Houston - I/O port access header */

#ifndef IO_H
#define IO_H

/* Read a byte from an I/O port */
unsigned char inb(unsigned short port);

/* Write a byte to an I/O port */
void outb(unsigned short port, unsigned char val);

/* Wait for I/O operation to complete (port 0x80) */
void io_wait(void);

#endif /* IO_H */
