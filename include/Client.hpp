/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   Client.hpp                                         :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: tanschpe <tanschpe@student.42wolfsburg.    +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/08/23 11:47:39 by tanschpe          #+#    #+#             */
/*   Updated: 2026/08/24 18:53:24 by tanschpe         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#ifndef CLIENT_HPP
# define CLIENT_HPP

#include "tempMono.hpp"

# define CLIENT_BUFFER_SIZE 4096

class Client
{
	public:
		void*	get_buffer(){return(_buffer->data());};
	private:
		int					_client_fd;
		std::vector<char>	_buffer[CLIENT_BUFFER_SIZE];
		// char				_buffer[CLIENT_BUFFER_SIZE];
		std::ifstream		_client_stream;
};

#endif