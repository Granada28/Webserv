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
#define TEMPMONO_HPP

#include <arpa/inet.h>
#include <cstring>
#include <fcntl.h>
#include <fstream>
#include <iostream>
#include <netinet/in.h>
#include <signal.h>
#include <sys/epoll.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
#include <utility>
#include <vector>

extern volatile __sig_atomic_t man_interrupt;

#define MAX_CLIENT_AMOUNT 1024
#define CLIENT_TIMEOUT_SEC 60
#define SWEEP_INTERVAL_SEC 1

void signal_handler(int something);

#endif
