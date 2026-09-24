

//old test



    std::cout << "===========First Parsing START=================\n" << std::endl;
    //Parse first get request
    parser.feed(request.data(), request.size());
    parser.process();
    if (parser.get_state() == PS_HEADERS_COMPLETE){
        //virtual_hosting(client);
        parser.chunked_or_length(); //will set error state if it fails

    }
    if (parser.get_state() == PS_ERROR){
        std::cout << parser.error_code() << std::endl;
        std::cout << "Send error response" << std::endl;
        return 1;
    }
    parser.process();
    parser.print_result();

    if(parser.is_complete())
    
        std::cout << "===========First Parsing FAILED =================\n" << std::endl;

    //std::cout << parser.get_raw()<< std::endl;

    std::cout << "===========SECOND Parsing START=================\n" << std::endl;
    //Parse second get request
    parser.reset();   /// THIS LINE IS VERY IMPORTANT
    parser.feed(request.data(), request.size());
    parser.process();
    if (parser.get_state() == PS_HEADERS_COMPLETE){
        //virtual_hosting(client);
        parser.chunked_or_length(); //will set error state if it fails

    }
    if (parser.get_state() == PS_ERROR){
        std::cout << parser.error_code() << std::endl;
        std::cout << "Send error response" << std::endl;
        return 1;
    }
    parser.process();
    parser.print_result();

    if(parser.is_complete())
        std::cout << "===========Second Parsing Is Complete=================\n" << std::endl;
    else
        std::cout << "===========Second Parsing FAILED =================\n" << std::endl;
