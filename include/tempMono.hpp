/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   tempMono.hpp                                       :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: jpaselt <jpaselt@student.42.fr>            +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/07/22 12:07:48 by tanschpe          #+#    #+#             */
/*   Updated: 2026/10/06 16:14:48 by jpaselt          ###   ########.fr       */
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

# define MAX_CLIENT_AMOUNT 1024

# define CLIENT_TIMEOUT_SEC 60
# define SWEEP_INTERVAL_SEC 1
# define TIMEOUT_M_SEC (CLIENT_TIMEOUT_SEC*1000)
# define TIMEOUT_N_SEC (CLIENT_TIMEOUT_SEC*1000000000L)

// # include "../src/server.cpp"

void signal_handler(int something);
// bool server_test();

#endif