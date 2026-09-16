/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   tempMono.hpp                                       :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: tanschpe <tanschpe@student.42wolfsburg.    +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/07/22 12:07:48 by tanschpe          #+#    #+#             */
/*   Updated: 2026/09/14 20:04:22 by tanschpe         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#ifndef TEMPMONO_HPP
# define TEMPMONO_HPP

# include <iostream>
# include <cstring>
# include <fcntl.h>
# include <sys/socket.h>
# include <sys/epoll.h>
# include <netinet/in.h>
# include <arpa/inet.h>
# include <unistd.h>
# include <fstream>
# include <signal.h>
# include <vector>
# include <utility>
# include <time.h>


extern volatile __sig_atomic_t man_interrupt;

# define TEST_PORT 9001
# define TEST_ADDR "127.0.0.1"
# define TEST_FILE "config/test_htmls/index_test.html"
# define TEST_RESPONSE "HTTP/1.1 200 OK\r\n\r\n"

# define MAX_CLIENT_AMOUNT 100

# define TIMEOUT_SEC 10
# define TIMEOUT_M_SEC (TIMEOUT_SEC*1000)
# define TIMEOUT_N_SEC (TIMEOUT_SEC*1000000000L)

# define LOGGING

// # include "../src/server.cpp"

void signal_handler(int something);
// bool server_test();

#endif