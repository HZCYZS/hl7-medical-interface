#include <stdio.h>
#include <vector>
#include <string>
#include <string.h>
#include <cstring>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <cerrno>
#include <iostream>
#include <netinet/tcp.h>
#include "json.hpp"
#include "log_to_fd.h"
#include "utf8_gbk.h"

#define	CMD_ORU_R01		"ORU^R01"
#define	CMD_ORU_Q02		"QRY^Q02"

bool parse_json_string(std::string json_str, nlohmann::json& data) {
	try {
		data = nlohmann::json::parse(json_str);
	}
	catch (const nlohmann::json::parse_error& e) {
		printf_to_log_fd(logerr, "fun:%s line: %d: JSON parse error: %s.\n", __FUNCTION__, __LINE__, e.what());
		return false;
	}
	return true;
}

int connectToLis(const char *ip_addr, int hton, int timeout_sec)
{
	struct sockaddr_in serverAddress;
	serverAddress.sin_family = AF_INET;
	serverAddress.sin_port = htons(hton);
	if (inet_pton(AF_INET, ip_addr, &(serverAddress.sin_addr)) <= 0) {
		printf_to_log_fd(logerr, "fun:%s line: %d: Invalid address or address not supported.\n", __FUNCTION__, __LINE__);
		return -1;
	}
	int		clientSocket = socket(AF_INET, SOCK_STREAM, 0);
	if (clientSocket == -1) {
		printf_to_log_fd(logerr, "fun:%s line: %d: Failed to create socket.\n", __FUNCTION__, __LINE__);
		return -1;
	}
	struct timeval timeout;
	timeout.tv_sec = timeout_sec;
	timeout.tv_usec = 0;
	//设置后面 rcv 函数时的超时。
	setsockopt(clientSocket, SOL_SOCKET, SO_RCVTIMEO, (char *)&timeout, sizeof(struct timeval));

	//链接都是在局域网中，connect时，没必要用系统的6次重试，2次链接不成功直接失败。3s, 只有这个参数可以控制connect超时。
	int syncnt = 2;	// 1 + 2，3
	if (setsockopt(clientSocket, IPPROTO_TCP, TCP_SYNCNT, &syncnt, sizeof(syncnt)))	
	{
		int errorCode2 = errno;
		printf_to_log_fd(logerr, "fun:%s line: %d: setsockopt(TCP_SYNCNT). Error code:%d.\n", __FUNCTION__, __LINE__, errorCode2);
	}
	int connectRes = connect(clientSocket, (struct sockaddr*)&serverAddress, sizeof(serverAddress));
	if (connectRes == -1)
	{
		int errorCode2 = errno;
		printf_to_log_fd(logerr, "fun:%s line: %d: Failed in connecting to Lis. Error code:%d.\n", __FUNCTION__, __LINE__, errorCode2);
		close(clientSocket);
		return -1;
	}
	return clientSocket;
}

std::string  hl7_msg_to_printable_msg(const char *str)
{
	std::string		out_msg;
	char			buf[10];
	out_msg = "\n";
	for (; *str; str++)
	{
		if (*str >= 0x20)
		{
			out_msg += *str;
		}
		else
		{
			sprintf(buf, "\\%02x", *(unsigned char *)str);
			out_msg += buf;
			if (*(unsigned char *)str < 0x20 )
			{
				out_msg += "\n";
			}
		}
	}
	return out_msg;
}


//分割字符串函数。按ch分割出来。
int split_string(const std::string &str_in, char ch, std::vector<std::string> & ve_str)
{
	std::string str = str_in;	//为了不破坏原始字符串，拷贝一份出来操作。
	ve_str.resize(0);
	std::string::size_type	pos;
	while ((pos = str.find(ch)) != std::string::npos) {
		ve_str.push_back(str.substr(0, pos));
		str.erase(0, pos + 1);
	}
	if (!str.empty()) {
		ve_str.push_back(str);
	}
	return ve_str.size();
}

//字符串切割成hl7协议。会剪切掉str中已经切走的部份。
int split_hl7(std::string &str, std::vector<std::string> & hl7_list)
{
	std::string		print_msg = hl7_msg_to_printable_msg(str.c_str());
	printf_to_log_fd(loginfo, "fun:%s line: %d:split_hl7:%s\n", __FUNCTION__, __LINE__, print_msg.c_str());
	hl7_list.resize(0);
	while (1)
	{
		std::string::size_type	pos_start = str.find('\v');
		std::string::size_type	pos_end = str.find("\x1c\r");
		if (pos_start == std::string::npos || pos_end == std::string::npos)
		{//不是一个完整的包。
			return 0;
		}
		if (pos_start + 1 > pos_end)
		{//错误的包。
			printf_to_log_fd(logerr, "%s[%d]: pos_start(%d) + 1 > pos_end(%d) \n", __FUNCTION__, __LINE__, pos_start, pos_end);
			return -1;
		}
		hl7_list.push_back(str.substr(pos_start + 1, pos_end - pos_start - 1));
		str.erase(0, pos_end + 2);
	}
	return 0;
}

std::string	hl7_get_msg_str(const nlohmann::json &dataJson, const char *key, int pos)
{
	std::string str;
	try
	{
		str = dataJson.at(key)[pos];	//一定会有 sentID的，没有这一行直接异常。
	}
	catch (const nlohmann::json::exception& e) {
		printf_to_log_fd(loginfo, "get sentID failed, error:%s!\n", e.what());
	}	//不同的异常从上向下开始比较，如果比较成功，才走对应流程。最后一定要留下...是全部
	catch (...) {
		printf_to_log_fd(loginfo, "get sentID failed, unkown error!\n");
	}
	return str;
}

void hl7_set_msg_str(const nlohmann::json &dataJson, const char *key, int pos, const std::string& str)
{
	try
	{
		nlohmann::json  array_json = dataJson.at(key);
		array_json[pos] = str;
	}
	catch (const nlohmann::json::exception& e) {
		printf_to_log_fd(loginfo, "get sentID failed, error:%s!\n", e.what());
	}	//不同的异常从上向下开始比较，如果比较成功，才走对应流程。最后一定要留下...是全部
	catch (...) {
		printf_to_log_fd(loginfo, "get sentID failed, unkown error!\n");
	}
}

//只需要一个decode，大部份情况只有一个 key，除了DSP
//从功能上来讲，这个函数应该比较单纯的解码包的内容，不应该涉及包头和包尾，
//所以进来的包一定是去头的
void depackage_Hl7_to_json(std::string& hl7_str, nlohmann::json& hl7_json)
{
	std::string		print_msg = hl7_msg_to_printable_msg(hl7_str.c_str());
	printf_to_log_fd(loginfo, "fun:%s line: %d:depackage_Hl7_to_json:%s\n", __FUNCTION__, __LINE__, print_msg.c_str());
	nlohmann::json  dsp_array = nlohmann::json::array();
	std::vector<std::string> segments;
	split_string(hl7_str, '\r', segments);
	for (size_t i = 0; i < segments.size(); i++)
	{
		nlohmann::json  one_line_array = nlohmann::json::array();
		std::vector<std::string> one_line;
		if (split_string(segments[i], '|', one_line) <= 0)
		{//key都没有？忽略。
			continue;
		}
		std::string	& key = one_line[0];
		for (size_t n = 1; n < one_line.size(); n++)
		{
			one_line_array.push_back(convertGBKtoUTF8(one_line[n]));
		}
		if ("DSP" == key)
		{
			dsp_array.push_back(one_line_array);
		}
		else
		{
			hl7_json[key] = one_line_array;
		}
	}
	hl7_json["DSP"] = dsp_array;	//无论如何都填上，不会有坏处。
	return ;
}

std::string json_array_to_hl7message(const nlohmann::json& json_array, const std::string& data_type)
{
	std::string hl7_message = data_type + "|";
	for (unsigned int i = 0; i < json_array.size(); i++) {
		hl7_message += convertUTF8toGBK(json_array[i]);
		hl7_message += "|";
	}
	hl7_message += "\r";
	return hl7_message;
}

std::string create_OBX_messages(const nlohmann::json& obx_array)
{
	std::string messages;
	std::string	obx = "OBX";
	for (size_t	i = 0 ; i < obx_array.size(); i++)
	{		
		messages += json_array_to_hl7message(obx_array[i], obx);
	}
	return messages;
}
//将json转成 hl7 字符串。
//只有OBX要特殊处理一下。
int package_json_to_Hl7(const nlohmann::json& hl7_json, std::string& hl7_str)
{
	hl7_str = "\v";
	std::string		one_line;
	const nlohmann::json key_list = hl7_json.at("keys");
	for (size_t i = 0; i < key_list.size(); i++)
	{
		const std::string & key = key_list[i];
		if (!hl7_json.contains(key))
		{//没有数据，报错误。
			return -1;
		}
		if (key == "OBX")
		{
			hl7_str += create_OBX_messages(hl7_json.at(key));
		}
		else
		{
			hl7_str += json_array_to_hl7message(hl7_json.at(key), key);
		}
	}
	hl7_str += "\x1c\r";
	return 0;
}

bool sendMessageToLIS(int& clientSocket, const std::string& message)
{
	if (send(clientSocket, message.c_str(), message.size(), 0) !=
		-1)
	{
		std::string		print_msg = hl7_msg_to_printable_msg(message.c_str());
		printf_to_log_fd(loginfo, "fun:%s line: %d:Succeeded in sending message to Lis: %s\n", __FUNCTION__, __LINE__, print_msg.c_str());
		return true;
	}
	else
	{
		int errorCode = errno;
		printf_to_log_fd(logerr, "fun:%s line: %d: Failed in sending message to Lis.Error code %d.\n", __FUNCTION__, __LINE__, errorCode);
		return false;
	}
}

bool receiveMessageFromLIS(const int clientSocket, std::string& message)
{
	message = "";
	const int buffSize = 4096;
	char messageStr[buffSize + 1];
	ssize_t bytesRead = recv(clientSocket, messageStr, buffSize, 0);
	if (bytesRead < 0)
	{
		int errorCode2;
		errorCode2 = errno;
		printf_to_log_fd(logerr, "fun:%s line: %d:Failed in recieving message from LIS. Error code:%d.\n", __FUNCTION__, __LINE__, errorCode2);
		return false;
	}
	messageStr[bytesRead] = 0;	//让字符串结束符号。
	message = messageStr;
	return true;
}

void send_ack(int clientSocket, const nlohmann::json& ackJson, const std::string& msgID)
{//ack包，就忽略全部错误吧。
	std::string ack_message;
	hl7_set_msg_str(ackJson, "MSA", 1, msgID);
	package_json_to_Hl7(ackJson, ack_message);
	sendMessageToLIS(clientSocket, ack_message);
}

int rcv_msg_from_list(const nlohmann::json& dataJson, int clientSocket, const std::string& cmd, std::string& outStr)
{
	std::string		all_msg;
	std::vector<std::string>	hl7_list;
	int				pkt_index = 0;
	std::string		one_msg;
	std::string		send_msh_msgID = hl7_get_msg_str(dataJson, "MSH", 8);
	while (1)
	{
		if (!receiveMessageFromLIS(clientSocket, one_msg))
		{
			return -1;
		}
		all_msg += one_msg;
		if (split_hl7(all_msg, hl7_list) != 0)
		{
			return -1;
		}
		for (size_t i = 0; i < hl7_list.size(); i++, pkt_index++)
		{
			nlohmann::json hl7_json;
			depackage_Hl7_to_json(hl7_list[i], hl7_json);
			std::string	rcv_msh_msgID = hl7_get_msg_str(hl7_json, "MSH", 8);
			std::string	rcv_msa_msgID = hl7_get_msg_str(hl7_json, "MSA", 1);
			std::string ackCode = hl7_get_msg_str(hl7_json, "MSA", 0);
			std::string ERRmessage = hl7_get_msg_str(hl7_json, "ERR", 0);
			std::string responseStatus = hl7_get_msg_str(hl7_json, "QAK", 1);
			printf_to_log_fd(loginfo, "fun:%s line: %d: send_msh_msgID:%s, rcv_msh_msgID:%s, rcv_msa_msgID:%s, ackCode:%s ERRmessage:%s responseStatus:%s\n", __FUNCTION__, __LINE__, 
				send_msh_msgID.c_str(), rcv_msh_msgID.c_str(), rcv_msa_msgID.c_str(),  ackCode.c_str(), ERRmessage.c_str(), responseStatus.c_str());
			if (0 == pkt_index)
			{//2种 ack 包。
				if (rcv_msa_msgID != send_msh_msgID || ackCode != "AA")
				{//失败了？没有数据了。
					printf_to_log_fd(logerr, "fun:%s line: %d: send_msh_msgID:%s != rcv_msa_msgID:%s or ackCode:(%s) != AA \n", __FUNCTION__, __LINE__, send_msh_msgID.c_str(), rcv_msa_msgID.c_str(), ackCode.c_str());
					return -1;
				}
				if (cmd == CMD_ORU_R01)
				{//ACK成功后，ORU就应该返回0了。
					return 0;
				}
				if (responseStatus != "OK")
				{//没有数据？
					printf_to_log_fd(logerr, "fun:%s line: %d: responseStatus != OK\n", __FUNCTION__, __LINE__, send_msh_msgID.c_str(), rcv_msa_msgID.c_str(), responseStatus.c_str());
					return -1;
				}
				continue;	//下次就会处理下一个非ack包了。
			}
			//第二个包，只可能 DSR^Q03包。收到有用数据，然后需要回一个ACK包，
			outStr = hl7_json.dump();
			send_ack(clientSocket, dataJson.at("ACK"), rcv_msh_msgID);
			return 0;
		}
	}
}

int cpp_test_list_server(char *ip, int port, int timeout_sec)
{
	printf_to_log_fd(loginfo, "start %s[%d] ip:%s, port:%d\n", __FUNCTION__, __LINE__, ip, port);
	int	err = -1;
	int clientSocket = connectToLis(ip, port, timeout_sec);
	if (clientSocket > 0 )
	{//链接失败。
		close(clientSocket);
		err = 0;
	}
	printf_to_log_fd(loginfo, "end %s[%d]\n", __FUNCTION__, __LINE__);
	return err;
}

int cpp_hl7_cmd(char *ip_addr, int hton, const std::string& cmd, char *in_json_str, char *out_64k_json_str, int timeout_sec)
{
	int		err;
	printf_to_log_fd(loginfo, "start %s[%d] ip:%s, port:%d cmd:%s, in_json_str:%s, time_out:%d\n", __FUNCTION__, __LINE__, ip_addr, hton, cmd.c_str(), in_json_str, timeout_sec);

	nlohmann::json	 dataJson;
	if (!parse_json_string(std::string(in_json_str), dataJson))
	{
		return -1;
	}	
	std::string send_message;	
	err = package_json_to_Hl7(dataJson, send_message);
	if (err)
	{//出错了，不能继续了，返回错误代码。
		return err;
	}
	int clientSocket = connectToLis(ip_addr, hton, timeout_sec);
	if (clientSocket < 0)
	{//链接失败。
		return -1;
	}
	std::string print_msg = hl7_msg_to_printable_msg(send_message.c_str());
	printf_to_log_fd(loginfo, "package_json_to_Hl7 %s[%d] send_message:%s\n", __FUNCTION__, __LINE__, print_msg.c_str());
	if (!sendMessageToLIS(clientSocket, send_message))
	{
		close(clientSocket);
		return -1;
	}
	if (cmd == CMD_ORU_R01 && dataJson.contains("wait_ack") && dataJson.at("wait_ack").is_boolean() && dataJson.at("wait_ack") == false )
	{//ORU，不需要ACK时，直接返回成功
		printf_to_log_fd(loginfo, "end %s[%d] ORU without ack!\n", __FUNCTION__, __LINE__);
		close(clientSocket);
		return 0;
	}

	std::string	outStr;
	err = rcv_msg_from_list(dataJson, clientSocket, cmd, outStr);
	printf_to_log_fd(loginfo, "end %s[%d] outStr:%s\n", __FUNCTION__, __LINE__, outStr.c_str());
	if (err == 0 && outStr.size() < 0xffff)
	{
		strcpy(out_64k_json_str, outStr.c_str());
	}
	close(clientSocket);
	return err;
}

#ifdef __cplusplus
extern "C" {
#endif 

	void set_log_fd_and_level(int log_fd, int loglevel)
	{
		set_log_fd(log_fd, loglevel);
	}

	//测试TCP/IP链接Lis服务是否成功，如果链接成功，返回0，失败返回错误代码。
	int	test_lis_server(char *ip, int port, int time_out)
	{
		int	err;
		printf_to_log_fd(loginfo, "start %s[%d]\n", __FUNCTION__, __LINE__);
		try
		{
			err = cpp_test_list_server(ip, port, time_out);
		}
		catch (...)
		{
			printf_to_log_fd(logerr, "fun:%s line: %d:%d: unknown exception!\n", __FUNCTION__, __LINE__);
			err = -1;
		}
		printf_to_log_fd(loginfo, "end %s[%d]\n", __FUNCTION__, __LINE__);
		return err;
	}

	//用TCP/IP协议执行 hl7通信命令。
	//ip:   lis系统的IP
	//port: lis系统的PORT, 
	//cmd:  要执行的功能
	//json: 输入参数: json字符串格式。需要找第三方库去解析json字符串。
	//out_64k_str: 输出数据。json格式的字符串，最多只能存放 64K那么大，超过后会崩溃。
	//int timeout: 当要等待 ack 时，等待的超时时间，单位为秒。
	//如果命令行执行成功，返回0，否则返回错误代码。	
	/*
	//cmd: 说明：	
	"QRY^Q02": 工作单查询通信: 包括了所查询样本的编号信息, in_json_str中包含查询样本的编号信息
	       具体的参数定义 谁来做？
		   out_64k_json_str中要返回这个样本的患者相关信息。具体的定义 谁来做？
	"ORU^R01": 检验结果数据的传输。in_json_str中包括消息编号、发送时间、消息分隔符和编码方式等通信信息
			具体的参数定义 谁来做？
		 : 	
	*/
	int	hl7_cmd(char *ip, int port, char *cmd, char *in_json_str, char *out_64k_json_str, int time_out)
	{
		int	err;
		try
		{
			printf_to_log_fd(loginfo, "start %s[%d] ip:%s, port:%d\n", __FUNCTION__, __LINE__, ip, port);			
			err = cpp_hl7_cmd(ip, port, std::string(cmd), in_json_str, out_64k_json_str, time_out);
		}
		catch (...)
		{
			printf_to_log_fd(logerr, "%s[%d]: unknown exception!\n", __FUNCTION__, __LINE__);
			err = -1;
		}

		printf_to_log_fd(loginfo, "end %s[%d]\n", __FUNCTION__, __LINE__);
		return err;
	}
#ifdef __cplusplus
}
#endif 
