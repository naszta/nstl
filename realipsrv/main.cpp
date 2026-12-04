#include "server.hpp"

#include <nstl/exception.hpp>
#include <nstl/global_init.hpp>
#include <nstl/logger.hpp>
#include <nstl/log_rotate.hpp>
#include <nstl/version.hpp>
#include <nstl/signal_barrier.hpp>

#include <boost/program_options.hpp>

#include <iostream>
#include <string_view>
#include <cstdlib>

namespace po = boost::program_options;

namespace
{
nstl::net::IpClass parse_ip_family(const std::string_view view_)
{
    if (view_ == "4")
    {
        return nstl::net::IpClass::Ipv4;
    }
    if (view_ == "6")
    {
        return nstl::net::IpClass::Ipv6;
    }
    if (view_ == "all")
    {
        return nstl::net::IpClass::IpvAll;
    }
    NSTL2_THROW_EXCEPTION(view_ << " is not valid IP family");
}
}

int main(int argc_, char** argv_)
{
    bool verbose = false;
    bool show_help = false;
    bool show_version = false;
    bool json_log = true;
    std::string ip_version{ "4" };
    std::uint16_t server_port = 0;
    std::string log_file;

    po::options_description desc("Allowed options");
    desc.add_options()
        ("port,p", po::value(&server_port)->required(), "config file path")
        ("ip", po::value(&ip_version), "IP version (4, 6 or all; default 4)")
        ("logfile,l", po::value(&log_file), "log file (if not set: stdout)")
        ("verbose,v", po::bool_switch(&verbose)->implicit_value(true), "Verbose logs")
        ("help,h", po::bool_switch(&show_help)->implicit_value(true), "Show help")
        ("version", po::bool_switch(&show_version)->implicit_value(true), "Show version")
        ("json,j", po::value(&json_log), "json logging");
    po::variables_map vm;
    try
    {
        po::store(po::parse_command_line(argc_, argv_, desc), vm);
        po::notify(vm);
    }
    catch (const std::exception& exc_)
    {
        std::cerr << "Failed argument processing:\n" << exc_.what() << "\n" << std::endl;
        std::cout << desc << std::endl;
        return EXIT_FAILURE;
    }
    if (show_help)
    {
        std::cout << desc << std::endl;
        return EXIT_FAILURE;
    }
    if (show_version)
    {
        std::cout << "Version: " << nstl::version() << std::endl;
        return EXIT_SUCCESS;
    }

    const nstl::global_init instance{ true };
    nstl::log::set_json_logging(json_log);
    const auto level = verbose ? nstl::log::level::Debug : nstl::log::level::Info;
    nstl::log_rotate(log_file);
    const auto logger = log_file.empty() ? nstl::log::Logger{ level } : nstl::log::Logger{ log_file, level };

    const auto family = parse_ip_family(ip_version);
    nstl::realip::server srv{ server_port, family };
    nstl::SignalBarrier barrier;
    barrier.wait();
	return EXIT_SUCCESS;
}